/* v5 x v8 on random calls: colour, depth, ids and return value must be the same */
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <arm_neon.h>
typedef unsigned char u8; typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned long long u64;
static int f3d_skip; static u8 *f3d_le_rt[2]; static u8 *f3d_rts[2]; static u32 f3d_hole[2];
static inline u8 *f3d_v3dx(u8 *rt) { return *(u8 **)(rt + 0x24000) + 0x34d000; }
#define F3D_W 512
#define F3D_PERSP 5
#define F3D_NAME R0
#include "/tmp/ref/old_v8.h"
#undef F3D_NAME
#define F3D_HOLES
#define F3D_NAME R1
#include "/tmp/ref/old_v8.h"
#undef F3D_HOLES
#undef F3D_1A_BODY
#undef F3D_NAME
#undef F3D_LIT
#define F3D_LIT 0
#define F3D_NAME L00
#include "/home/claude/rec/onion/f3d_v8.h"
#undef F3D_NAME
#undef F3D_LIT
#define F3D_LIT 0
#define F3D_NAME L01
#define F3D_HOLES
#include "/home/claude/rec/onion/f3d_v8.h"
#undef F3D_HOLES
#undef F3D_NAME
#undef F3D_LIT
#define F3D_LIT 1
#define F3D_NAME L10
#include "/home/claude/rec/onion/f3d_v8.h"
#undef F3D_NAME
#undef F3D_LIT
#define F3D_LIT 1
#define F3D_NAME L11
#define F3D_HOLES
#include "/home/claude/rec/onion/f3d_v8.h"
#undef F3D_HOLES
static u32 rn(void){ static u32 x=12345; x^=x<<13; x^=x>>17; x^=x<<5; return x; }
static double mz; static u32 cd,dd,hd,nd;

static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
typedef int (*fn)(u8*,u8*,u8*,u32,u32*,u32*,int,int,u8*);
/* lit_bench: o desenho de sempre (R0) contra a funcao propria (L), pontos com luz, todos visiveis; menor de 9 voltas, ABAB */
int main(void){ f3d_v8_init(); static u32 cb[33*512],db[33*512]; static u8 ids[33*512],poly[32],tc[64],tex[64*64]; static u32 pal[256],e32[512],tex32[64*64]; u8*edge=(u8*)e32;
 u8*rt=calloc(1,0x30000),*v=calloc(1,0x34e000); *(u8**)(rt+0x24000)=v; u32 k; int W[]={6,12,24,48,120},w,g,q,f,p;
 for(k=0;k<4096;k++){tex[k]=rn();tex32[k]=(rn()&0x1f1f1f)|31u<<24;} for(k=0;k<256;k++)pal[k]=(rn()&0x1f1f1f)|31u<<24;
 *(unsigned short*)(poly+2)=3; *(u32*)(poly+4)=31u<<16; *(u8**)(poly+12)=tc; *(u32**)(tc+16)=pal; *(unsigned short*)(tc+0x24)=64;*(unsigned short*)(tc+0x26)=64;
 for(p=1;p>=0;p--){ *(u8**)(tc+12)=p?tex:(u8*)tex32; tc[0x2e]=p;
 for(g=0;g<2;g++)for(w=0;w<5;w++){ double best[2]={1e18,1e18}; u32 n=W[w],h=22,it=200000/(n*h)+1;
  for(k=0;k<h;k++){*(s32*)(edge+k*4)=0x100000;*(s32*)(edge+0xb0+k*4)=0x800;*(unsigned short*)(edge+1408+k*4)=40+k;*(unsigned short*)(edge+1584+k*4)=n;
   *(u32*)(edge+704+k*4)=(k*16)<<16;*(u32*)(edge+880+k*4)=(n*6)|(n<<16);*(u32*)(edge+1056+k*4)=300|(200<<16);*(u32*)(edge+1232+k*4)=100|(50<<16);*(unsigned short*)(edge+1410+k*4)=250;*(unsigned short*)(edge+1586+k*4)=20;}
  *(unsigned short*)(edge+0x420)=300;*(unsigned short*)(edge+0x422)=200;*(unsigned short*)(edge+0x582)=250;
  for(q=0;q<9;q++)for(f=0;f<2;f++){ fn F=f?(g?L10:L00):R0; double t=0; u32 i; for(i=0;i<it;i++){ for(k=0;k<22*512;k++)db[k]=0xffffff; double a=now(); F(rt,edge,poly,h,cb,db,g,0,ids); t+=now()-a; } if(t<best[f])best[f]=t; }
  printf("%s, %s, linhas de %3u: %5.1f -> %5.1f ns por ponto (%+.1f%%)\n",p?"paleta":"32 bits",g?"varias cores":"uma cor",n,best[0]*1e3/it/(n*h),best[1]*1e3/it/(n*h),100*(best[1]/best[0]-1)); } }
 return 0;}
