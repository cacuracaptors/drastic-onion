
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <arm_neon.h>
typedef unsigned char u8; typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned long long u64;
static int f3d_skip; static inline u8 *f3d_v3dx(u8 *rt) { return *(u8 **)(rt + 0x24000) + 0x34d000; }
#define F3D_PERSP 5
#define F3D_NAME f_old
#include "f3d_old.h"
#undef F3D_NAME
#define F3D_NAME f_new
#include "f3d_v8.h"
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static u32 cb[32*512+64] __attribute__((aligned(64))),db[32*512+64] __attribute__((aligned(64))),e32[512]; static u8 ib[33*512],poly[32],tc[64],tex[64*64]; static u32 pal[256];
int main(){int s,k,r,v,y;u8*rt=calloc(1,0x30000),*vb=calloc(1,0x34e000),*edge=(u8*)e32;*(u8**)(rt+0x24000)=vb;f3d_v8_init();*(u32*)(vb+0x34d040)=8;
 static const char*nm[]={"recortado, 70% vazio","recortado, 40% vazio","semitransparente liso","vidro meio escondido","todo opaco (textura com alfa)"};
 for(s=0;s<5;s++){double best[2]={1e9,1e9};int gap=s==0?70:s==1?40:0;
  for(y=0;y<64;y++)for(k=0;k<64;k++)tex[y*64+k]=((k/8*7+y/8*13)*37%100)<gap?0:1+(k&63);
  for(k=0;k<256;k++)pal[k]=(rand()&0x1f1f1f)|(k?31u<<24:0);
  *(unsigned short*)(poly+2)=15&3;*(u32*)(poly+4)=(s==2||s==3?16u:31u)<<16|5u<<24;*(u8**)(poly+12)=tc;*(u8**)(tc+12)=tex;*(u32**)(tc+16)=pal;*(unsigned short*)(tc+0x24)=64;*(unsigned short*)(tc+0x26)=64;tc[0x2e]=1;
  for(y=0;y<22;y++){*(s32*)(edge+y*4)=500000;*(s32*)(edge+0xb0+y*4)=1000;*(u32*)(edge+704+y*4)=(y*8)<<16;*(u32*)(edge+880+y*4)=60*8;*(unsigned short*)(edge+1408+y*4)=100;*(unsigned short*)(edge+1584+y*4)=60;}
  *(unsigned short*)(edge+0x420)=200;*(unsigned short*)(edge+0x422)=200;*(unsigned short*)(edge+0x582)=200;
  for(r=0;r<400;r++)for(v=0;v<2;v++){double t;
   for(k=0;k<32*512;k++){cb[k]=0x1f101010;db[k]=s==3&&(k%512)<130?100:0xffffff;}memset(ib,63,sizeof ib);
   t=now();(v?f_new:f_old)(rt,edge,poly,22,cb,db,0,1,ib);t=now()-t;if(t<best[v])best[v]=t;}
  printf("%-32s %.1f -> %.1f us (%+.0f%%)\n",nm[s],best[0],best[1],100*(best[1]-best[0])/best[0]);}
}