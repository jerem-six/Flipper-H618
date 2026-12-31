// Only for Dolphin 2503 GLX on this board. One coherent U16 index ring.
// The game uses 0xffff as restart. No other indexed entrypoints in trace32.
#define _GNU_SOURCE
#include <GL/glx.h>
#include <arm_neon.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static PFNGLMAPBUFFERRANGEPROC map;
static PFNGLDRAWELEMENTSBASEVERTEXPROC draw;
static PFNGLDRAWRANGEELEMENTSBASEVERTEXPROC ranged;
static unsigned char *cpu,*gpu;
static size_t capacity;

static void *mapping(GLenum target, GLintptr off, GLsizeiptr size, GLbitfield flags){
 void *p=map(target,off,size,flags);
 if(target!=GL_ELEMENT_ARRAY_BUFFER || !p) return p;
 if(cpu) abort(); // Unexpected ring replacement. Never reuse a stale mapping.
 if(off || size!=8388608 || flags!=0xc2 || !ranged) return p;
 cpu=aligned_alloc(64,size);
 if(!cpu) return p;
 gpu=p;
 capacity=size;
 fprintf(stderr,"G31 index ring enabled\n");
 return cpu;
}

static void submit(GLenum mode, GLsizei count, GLenum type, const void *indices, GLint base){
 if(!cpu || count<=0){draw(mode,count,type,indices,base);return;}
 uintptr_t off=(uintptr_t)indices;
 if(type!=GL_UNSIGNED_SHORT || off%2 || off>=capacity || (size_t)count>(capacity-off)/2) abort();
 const uint16_t *src=(const uint16_t*)(cpu+off);
 uint16_t *dst=(uint16_t*)(gpu+off);
 uint16x8_t mn=vdupq_n_u16(65535), mx=vdupq_n_u16(0);
 int i=0;
 for(;i+8<=count;i+=8){
   uint16x8_t v=vld1q_u16(src+i);
   vst1q_u16(dst+i,v);
   mn=vminq_u16(mn,v);
   mx=vmaxq_u16(mx,vbicq_u16(v,vceqq_u16(v,vdupq_n_u16(65535))));
 }
 unsigned lo=vminvq_u16(mn),hi=vmaxvq_u16(mx);
 for(;i<count;i++){
   unsigned k=src[i]; dst[i]=k;
   if(k<lo)lo=k;
   if(k!=65535 && k>hi)hi=k;
 }
 if(lo<=hi) ranged(mode,lo,hi,count,type,indices,base);
 else draw(mode,count,type,indices,base);
}

static PFNGLSHADERSOURCEPROC original;
static void shader(GLuint id, GLsizei n, const GLchar *const* src,const GLint *len){
 size_t total=0;
 for(int i=0;i<n;i++)total+=len&&len[i]>=0?(size_t)len[i]:strlen(src[i]);
 char *buf=calloc(1,total+1024),*out=buf;
 if(!buf)abort();
 for(int i=0;i<n;i++){
  size_t sz=len&&len[i]>=0?(size_t)len[i]:strlen(src[i]);
  memcpy(out,src[i],sz);out+=sz;
 }
 char *p=strstr(buf,"tevin_a = int4(int3(0,0,0), 0)&");
 if(p && strstr(p,"tevin_b = int4(textemp.rgb, textemp.a)") &&
    strstr(p,"tevin_c = int4(rastemp.rgb, rastemp.a)") &&
    strstr(p,"tevin_d = int4(int3(0,0,0), 0);") && !strstr(buf,"// TEV stage 1")){
   char *end=strstr(p,"prev = prev & 255;");
   char *uv=strstr(buf,"int2 fixpoint_uv0 = int2(");
   if(uv && uv<p && strstr(uv,"textemp = sampleTextureWrapper(0u, tevcoord.xy, layer).rgba;")){
    const char *fast="vec2 uv0=tex0.z==0.0 ? tex0.xy : tex0.xy/tex0.z;\nrastemp=iround(col0*255.0);\ntextemp=iround(texture(samp[0],vec3(uv0,0.0))*255.0);\n";
    if(p-uv>strlen(fast)){memcpy(uv,fast,strlen(fast));memset(uv+strlen(fast),' ',p-uv-strlen(fast));fprintf(stderr,"native uv %u\n",id);}
   }
   const char *code="mediump uvec4 tx=uvec4(textemp)&255u;\nmediump uvec4 rc=uvec4(rastemp)&255u;\nmediump uvec4 factor=rc+(rc>>7u);\nmediump uvec4 product=tx*factor+128u;\nprev=ivec4(product>>8u);\n";
   if(end && end-p>(long)strlen(code)){
    memcpy(p,code,strlen(code));memset(p+strlen(code),' ',end-p-strlen(code));
    fprintf(stderr,"TEV u16 %u\n",id);
   }
 }
 const char *str=buf;original(id,1,&str,NULL);free(buf);
}

__GLXextFuncPtr glXGetProcAddress(const GLubyte *name){
 __GLXextFuncPtr (*get)(const GLubyte*)=dlsym(RTLD_NEXT,"glXGetProcAddress");
 __GLXextFuncPtr p=get(name);
 if(!p)return p;
 if(!strcmp((const char*)name,"glShaderSource")){original=(PFNGLSHADERSOURCEPROC)p;return (__GLXextFuncPtr)shader;}
 if(!strcmp((const char*)name,"glMapBufferRange")){
   map=(PFNGLMAPBUFFERRANGEPROC)p;
   ranged=(PFNGLDRAWRANGEELEMENTSBASEVERTEXPROC)get((const GLubyte*)"glDrawRangeElementsBaseVertex");
   return (__GLXextFuncPtr)mapping;
 }
 if(!strcmp((const char*)name,"glDrawElementsBaseVertex")){
   draw=(PFNGLDRAWELEMENTSBASEVERTEXPROC)p;
   return (__GLXextFuncPtr)submit;
 }
 return p;
}



#include <sched.h>
#include <unistd.h>
#include <dirent.h>
static void pin_threads(void){
 DIR* d=opendir("/proc/self/task");struct dirent*ent;int tid=0;long best=0;
 if(!d)return;
 while((ent=readdir(d))){
  int j=atoi(ent->d_name); if(!j)continue;
  char path[96],name[64]={0};long t=0;
  snprintf(path,sizeof path,"/proc/self/task/%d/comm",j);
  FILE*f=fopen(path,"r");if(!f)continue;fgets(name,sizeof name,f);fclose(f);
  if(strncmp(name,"CPU thread",10))continue;
  snprintf(path,sizeof path,"/proc/self/task/%d/schedstat",j);
  f=fopen(path,"r");if(!f)continue;fscanf(f,"%ld",&t);fclose(f);
  if(t>best){tid=j;best=t;}
 }
 closedir(d);if(!tid)return;
 cpu_set_t mask;
 CPU_ZERO(&mask);CPU_SET(3,&mask);
 if(sched_setaffinity(tid,sizeof mask,&mask))abort();
 CPU_ZERO(&mask);CPU_SET(2,&mask);
 if(sched_setaffinity(0,sizeof mask,&mask))abort();
 fprintf(stderr,"cpu3/video2\n");
}
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <ucontext.h>
#include <string.h>
__asm__(".include \"carry-v2.S\"\n");
extern void forest_four(void);
#include "objects.h"
__asm__(".include \"objects.S\"\n");
extern void forest_objects(void);
#define OPENSSL_SUPPRESS_DEPRECATED
#include <openssl/sha.h>
// Compare the generated blocks, normalizing only distant unconditional exits.
static int matches(uintptr_t addr,unsigned size,const unsigned char *want){
 uint32_t buf[184]; unsigned char digest[32]; SHA256_CTX ctx;
 memcpy(buf,(void*)addr,size);
 for(unsigned j=0;j<size/4;j++){
  unsigned v=buf[j],d=v&0x3ffffff;
  if((v>>26)==5 && d>0x800000 && d<0x3ff0000)buf[j]=5u<<26;
 }
 SHA256_Init(&ctx); SHA256_Update(&ctx,buf,size); SHA256_Final(digest,&ctx);
 return !memcmp(digest,want,32);
}
static const unsigned char sig0[]={0xe2,0xe3,0xbd,0x33,0x5a,0xb3,0xf5,0x34,0x4f,0x37,0x5a,0x62,0x33,0x7d,0xfb,0x7c,0x02,0xaa,0x34,0x7d,0xb2,0x9f,0xbe,0xf8,0x1a,0x00,0x3c,0xc9,0xd0,0x80,0x79,0xf1};
static const unsigned char sig1[]={0xbd,0x5e,0x03,0xf0,0xd9,0x15,0x4f,0xcc,0x5d,0x41,0x61,0x73,0xa6,0xd2,0x1e,0x71,0xd7,0xcf,0x4a,0xfe,0xf9,0xae,0x12,0x10,0xc8,0xd0,0xd2,0xe2,0x84,0xad,0xbf,0xbf};
static const unsigned char sig2[]={0x00,0x43,0x95,0xba,0xad,0x16,0x2a,0x52,0x9d,0xc9,0x2e,0x3b,0x46,0x4d,0x14,0x2d,0xf6,0xc0,0x34,0x23,0x3e,0x97,0xb8,0x69,0xc3,0x2c,0x30,0xe3,0x59,0x7f,0x07,0xdf};
static volatile sig_atomic_t object_active;
static uintptr_t lo,hi;

static volatile sig_atomic_t active;
static timer_t sample_timer;
static int armed;
static void sample(int sig,siginfo_t *info,void *ptr){
 uintptr_t pc=((ucontext_t*)ptr)->uc_mcontext.pc;
 if(active || !lo || pc<lo+4096 || pc+4096>hi)return;
 uintptr_t pg=0;
 for(unsigned off=0x180;off<=0x210;off+=4){
  uintptr_t at=pc-off;
  if(*(const uint32_t*)(at+0x15c)!=0xb94097bb)continue;
  if(matches(at-100,52,sig0) && matches(at+0x150,208,sig1)){pg=at;break;}
 }
 if(!pg)return;
 // Private Dolphin JIT cache only. CPU thread is outside the rewritten prefix.
 uint32_t *entry=(uint32_t*)(pg+0x15c);
 uintptr_t f=(uintptr_t)forest_four;
 uint32_t prologue[]={0x10000001,0x58000040,0xd61f0000,(uint32_t)f,(uint32_t)(f>>32)};
 memcpy(entry,prologue,sizeof prologue);
 __builtin___clear_cache((char*)entry,(char*)(entry+5));
 uintptr_t loop=0;
 for(uintptr_t q=pg-0x9000;q<pg-0x4000;q+=4){
   if(q>=lo && *(const uint32_t*)q==0xb9403bbb && matches(q,736,sig2)){loop=q;break;}
 }
 if(loop){
   uintptr_t fun=(uintptr_t)forest_objects;
   prologue[3]=fun;prologue[4]=fun>>32;
   memcpy((void*)loop,prologue,20);
   __builtin___clear_cache((char*)loop,(char*)loop+20);
   object_active=1;
 }
 active=1;
}
static void init_profile(void){
 FILE *fp=fopen("/proc/self/maps","r");char line[512];
 if(!fp)return;
 while(fgets(line,sizeof line,fp)){
 unsigned long a,b;if(sscanf(line,"%lx-%lx",&a,&b)==2 && strstr(line," rwxp ") && b-a>=16777216){lo=a;hi=b;}
 }
 fclose(fp);



 fprintf(stderr,"cache %lu MiB\n",(hi-lo)>>20);
}
static void start_timer(void){
 DIR* d=opendir("/proc/self/task");struct dirent*ent;int tid=0;long best=0;
 while((ent=readdir(d))){
  int j=atoi(ent->d_name); if(!j)continue;
  char path[96],name[64]={0};long t=0;
  snprintf(path,sizeof path,"/proc/self/task/%d/comm",j);
  FILE*f=fopen(path,"r");if(!f)continue;fgets(name,sizeof name,f);fclose(f);
  if(strncmp(name,"CPU thread",10))continue;
  snprintf(path,sizeof path,"/proc/self/task/%d/schedstat",j);
  f=fopen(path,"r");if(!f)continue;fscanf(f,"%ld",&t);fclose(f);
  if(t>best){tid=j;best=t;}
 }
 closedir(d);if(!tid)return;
 fprintf(stderr,"sample CPU %d\n",tid);
 struct sigaction sa={.sa_sigaction=sample,.sa_flags=SA_SIGINFO|SA_RESTART};
 if(sigaction(SIGRTMIN+9,&sa,NULL)) return;
 struct sigevent sev={.sigev_notify=SIGEV_THREAD_ID,.sigev_signo=SIGRTMIN+9};
 sev._sigev_un._tid=tid;
 
 if(timer_create((clockid_t)((~(unsigned)tid<<3)|6),&sev,&sample_timer))return;
 struct itimerspec it={{0,500013},{0,500013}};
 armed=!timer_settime(sample_timer,0,&it,NULL);
}
static unsigned swaps;
void glXSwapBuffers(Display *d,GLXDrawable w){
 static int done;
 if(++swaps==120)pin_threads();
 if(swaps==390){init_profile();start_timer();}
 if((active||swaps>=1000)&&!done&&armed){done=1;timer_delete(sample_timer);if(active)fprintf(stderr,"four enabled %u objects=%d\n",swaps,object_active);}
 if(swaps==1000)fprintf(stderr,"activated=%d\n",active);
 ((void(*)(Display*,GLXDrawable))dlsym(RTLD_NEXT,"glXSwapBuffers"))(d,w);
}
