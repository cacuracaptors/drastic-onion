#include <arm_neon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef unsigned char u8; typedef unsigned int u32;
#define HIDDEN
#ifndef FOG_PF
#define FOG_PF 48
#endif
#include "fog.h"
void orig_w(const u32 *d, u8 *w, const u8 *tb, u32 par); void orig_m(u32 *dst, const u32 *src, const u8 *w, u32 fc);
static double now(void){struct timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static u32 rt[2][0x8000] __attribute__((aligned(64))), a[196608] __attribute__((aligned(64))), b[196608] __attribute__((aligned(64)));
static u8 w[512] __attribute__((aligned(16))), tb[64] __attribute__((aligned(16)));
static void bin(u32 *dst, u32 *r, u32 par, u32 fc, int m){int y;for(y=0;y<32;y++){if(!m){orig_w(r+0x4000+y*512,w,tb,par);orig_m(dst+y*512,r+y*512,w,fc);}else fog_row_4x(dst+y*512,r+y*512,r+0x4000+y*512,tb,par,fc);}}
static u32 rn(void){return (u32)rand()<<17^(u32)rand()<<3^(u32)rand();}
int main(int c,char**v){int t,i,bad=0;
 for(t=0;t<(c>1?0:3000);t++){u32 par=(rn()%12)|(rn()&0x7fff)<<16,fc=rn()&0x1f3f3f3f,lim=rn()&0xffffff,q=rn();
  for(i=0;i<32;i++)tb[i]=t&1?rn()&127:(i*4>127?127:i*4);if(t%3==0)tb[0]=0;for(i=0;i<32;i++)tb[32+i]=tb[i<31?i+1:31]-tb[i];
  for(i=0;i<512;i++){rt[0][i]=(rn()&0x1f3f3f3f)|(rn()&3?0x80000000u:0);rt[0][0x4000+i]=(q&1?(rn()%(lim+1)):((par>>16)<<9)+(rn()&0x3ff)-(i<256?0x400:0))|rn()<<24;}
  orig_w(rt[0]+0x4000,w,tb,par);orig_m(a,rt[0],w,fc);fog_row_4x(b,rt[0],rt[0]+0x4000,tb,par,fc);if(memcmp(a,b,2048))bad++;}
 printf("diferentes: %d de %d\n",bad,t);
 if(c>1){for(i=0;i<32;i++)tb[i]=i*4;for(i=0;i<32;i++)tb[32+i]=4;int k,m,z;
  for(z=0;z<3;z++){u32 par=6|0x2000<<16;for(i=0;i<0x4000;i++){rt[0][i]=rt[1][i]=rn()|0x80000000u;rt[0][0x4000+i]=rt[1][0x4000+i]=z==0?0x100000:z==1?((i>>5)&1?0x100000:0x500000+i):0x500000+i*16;}
  for(k=0;k<2;k++)for(m=0;m<2;m++){double s=0;int f;for(f=0;f<40;f++){int n;for(n=0;n<12;n++){memset(rt[n&1],n,0x1000);double q=now();bin(a+n*16384,rt[n&1],par,0x123456,m);s+=now()-q;}}printf("neblina %s: %s %.2f ms por imagem\n",z==0?"nenhuma":z==1?"metade":"toda",m?"nova":"original",s/40/1000);}}}
 return bad!=0;}
