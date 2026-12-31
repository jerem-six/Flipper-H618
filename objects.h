#include <arm_neon.h>
#include <math.h>
static inline unsigned get16(const unsigned char*p){unsigned short v;memcpy(&v,p,2);return __builtin_bswap16(v);}
static inline float getf(const unsigned char*p){unsigned v;float f;memcpy(&v,p,4);v=__builtin_bswap32(v);memcpy(&f,&v,4);return f;}
static inline void put32(unsigned char*p,unsigned v){v=__builtin_bswap32(v);memcpy(p,&v,4);}
static inline int ram(unsigned a,unsigned n){return (a-0x80000000u)<0x1800000u-n;}
static inline void twice(unsigned *r,int off,double v){memcpy((char*)r+off,&v,8);memcpy((char*)r+off+8,&v,8);}
#define R(x) r[(x)/4]
__attribute__((noinline,used,visibility("hidden"))) void skip_far(unsigned *r,unsigned char *mem){
 unsigned i=R(56)+1,k=R(60)+10,stack=R(28),flags=R(44)+i,parity=R(136);
 if(R(860)<5||R(860)>65536||(int)R(752)<=152||!(R(736)&8192)||R(48)!=0x43300000)return;
 unsigned n=R(860)-1;if(n>128)n=128;
 if(!ram(flags,n)||!ram(k,10*n)||!ram(parity,8)||!ram(stack,64))return;

 if(R(140)!=0x80040000||R(144)!=R(140)||R(148)!=R(140)||R(68)!=R(140)||parity!=stack+8||stack<0x81400000||k<0x80020000||k+10*n>0x80040000||R(44)!=0x8140b0b0||i>65535)return;
 unsigned char *b=mem+0x80040000;
 float bias=getf(b+0x272c),sx=getf(b+0x28dc),ox=getf(b+0x28e0),sz=getf(b+0x28e4),oz=getf(b+0x273c);
 float p0=getf(mem+parity),p1=getf(mem+parity+4);
 double eye;memcpy(&eye,r+148,8);
 if(bias!=0x1.000008p52||!isnormal(sx)||!isnormal(ox)||!isnormal(sz)||!isnormal(oz)||!isnormal(p0)||!isnormal(p1)||!isfinite(eye))return;
 unsigned j=0,which=0;float radius=0,delta=0;
 unsigned cycles=R(752);
 if(n>(cycles-1)/38)n=(cycles-1)/38;
 // Bound the radius over every possible unsigned 16-bit x and both parities.
 // For a fixed sign of scale the extrema are at the two endpoints.
 float limit=fmaxf(ox,fmaxf(__builtin_fmaf(p0,65535.f*sx,ox),__builtin_fmaf(p1,65535.f*sx,ox)));
 if(isfinite(limit)){
  const float64x2_t eye2=vdupq_n_f64(eye);
  for(;j+4<n;j+=4){
   uint32_t mask;memcpy(&mask,mem+flags+j,4);if(mask)break;
   const unsigned char *q=mem+k+j*10;
   uint16x4_t z={get16(q),get16(q+10),get16(q+20),get16(q+30)};
   float32x4_t t=vfmaq_n_f32(vdupq_n_f32(oz),vcvtq_f32_u32(vmovl_u16(z)),sz);
   float32x4_t d=vcvt_high_f32_f64(vcvt_f32_f64(vsubq_f64(eye2,vcvt_f64_f32(vget_low_f32(t)))),
      vsubq_f64(eye2,vcvt_high_f64_f32(t)));
   if(!(vminvq_f32(vabsq_f32(d))>limit))break;
  }
  if(j)--j; // Replay the last skipped record to materialize exact scratch state.
 }
 for(;j<n;j++){
  const unsigned char *p=mem+k+j*10;
  if(mem[flags+j])break;
  unsigned w=(i+j+get16(p+8))&1;
  float rad=__builtin_fmaf(w?p1:p0,(float)get16(p+4)*sx,ox);
  float dz=(float)(eye-(double)__builtin_fmaf((float)get16(p),sz,oz));
  if(!(rad<fabsf(dz)))break;
  radius=rad;delta=dz;which=w;
 }
 if(!j)return;
 unsigned pos=k+(j-1)*10;
 unsigned z=get16(mem+pos)^0x80000000u,x=get16(mem+pos+4)^0x80000000u;
 put32(mem+stack+32,0x43300000);put32(mem+stack+36,x);
 put32(mem+stack+40,0x43300000);put32(mem+stack+44,z);
 R(36)=0; R(52)=z; R(56)=i+j-1; R(60)=pos; R(64)=which*4;
 R(672)=0;R(676)=0xf7ffffff;
 twice(r,160,delta);twice(r,256,sx);twice(r,288,sz);twice(r,304,oz);
 twice(r,320,bias);twice(r,352,radius);
 double q=which?p1:p0,t=ox;
 memcpy(r+84,&q,8);memcpy(r+86,&t,8);
 R(860)-=j;R(752)-=38*j;
}
#undef R
