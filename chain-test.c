#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
extern int forest_four(void*,uintptr_t);
unsigned seed=125;
float rnd(){seed=1664525u*seed+1013904223u;return (int)seed/10000000.f;}
int main(){
 _Alignas(16) unsigned char buf[1024]={0};
 uint32_t *w=(void*)buf;double *d=(void*)buf;
 int chains=0;
 for(int i=0;i<1000000;i++){
  int n=1+i%64,cycles=i%820;
  w[37]=0x80000000;w[36]=88;w[35]=w[37]+8*n;w[188]=cycles;
  d[80]=rnd();d[82]=rnd();if(i%41==0)d[80]+=0x1p-32;d[76]=i%2?100:5000;
  unsigned be[128];float xs[64],ds[64];int ok[64];
  for(int j=0;j<n;j++){
   float a=rnd(),b=rnd();if(i%23==0 && j==8)a=0;if(i%17==0 && j==12)b=NAN;
   unsigned u,v;memcpy(&u,&a,4);memcpy(&v,&b,4);
   be[2*j]=__builtin_bswap32(u);be[2*j+1]=__builtin_bswap32(v);
   float x=(float)(d[80]-b),y=(float)(d[82]-a);xs[j]=x*x;ds[j]=fmaf(y,y,xs[j]);
   ok[j]=ds[j]>d[76]&&isnormal(a)&&isnormal(b);
  }
  int j=0,hit=0,last=-1;
  while(d[80]==(double)(float)d[80]&&n-j>=4&&cycles>44&&ok[j]&&ok[j+1]&&ok[j+2]&&ok[j+3]){
   cycles-=44;j+=3;last=j;
   if(cycles<=48||n-j<5){hit=1;break;}
   cycles-=4;j++;
  }
  int res=forest_four(buf,(uintptr_t)be-0x80000000);
  if(res!=hit||w[188]!=cycles||w[36]!=88+4*j||w[37]!=0x80000000+8*j||
    (last>=0&&(d[20]!=ds[last]||d[21]!=ds[last]||d[44]!=xs[last]||d[45]!=xs[last]))){printf("bad %d\n",i);return 1;}
  chains+=last>3;
 }
 printf("1000000 pass, %d multiple groups\n",chains);
}
