#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "objects.h"
#define R(x) r[(x)/4]
static void pf(unsigned char*p,float a){unsigned u;memcpy(&u,&a,4);put32(p,u);}
static double read_d(unsigned *r,int off){double a;memcpy(&a,(char*)r+off,8);return a;}
int main(){
 unsigned char *m=calloc(1,0x1800000);uintptr_t base=(uintptr_t)m-0x80000000;
 unsigned char *b=m+0x40000;
 put32(b+0x272c,0x59800004);pf(b+0x28dc,0.0001f);pf(b+0x28e0,0.003f);pf(b+0x28e4,0.0002f);pf(b+0x273c,-3.0f);
 pf(m+0x1432518,0.35f);pf(m+0x143251c,0.5f);
 unsigned r[256]={0};unsigned cnt=0;
 for(int i=0;i<200000;i++){
  R(28)=0x81432510;R(44)=0x8140b0b0;R(136)=R(28)+8;R(140)=R(144)=R(148)=R(68)=0x80040000;R(48)=0x43300000;
  R(56)=0;R(60)=0x8002fff6;R(736)=8192;R(752)=i%1700;R(860)=100;
  double eye=(i%10)*.25;memcpy(r+148,&eye,8);
  unsigned char *p=m+0x30000;
  for(int j=0;j<450;j++)p[j]=rand();
  unsigned flag=i%3==0?i%44+1:0;
  memset(m+0x140b0b0,0,100); if(flag)m[0x140b0b0+flag]=1;
  int n=0;float rad=0,dz=0;
  if(i>=0 && R(752)>152)for(;n<(int)(R(752)-1)/38;n++){
   if(n+1==flag)break;
   int bit=(n+1+get16(p+10*n+8))&1;
   double z=(double)(0x80000000u+get16(p+10*n))-2147483648.;
   double x=(double)(0x80000000u+get16(p+10*n+4))-2147483648.;
   float f=fmaf(bit?.5f:.35f,(float)x*.0001f,.003f),g=eye-(double)fmaf((float)z,.0002f,-3.f);
   if(!(f<fabsf(g)))break;
   rad=f;dz=g;
  }
  skip_far(r,(void*)base);
  if(R(56)!=n||R(752)!=i%1700-38*n||R(860)!=100-n||(n&&(read_d(r,352)!=rad||read_d(r,160)!=dz))){printf("mismatch %d %d %d\n",i,n,R(56));return 1;}
  cnt+=n;
 }
 printf("200000 passes, %u rejections\n",cnt);
}
