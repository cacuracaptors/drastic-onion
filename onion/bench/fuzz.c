/* v5 x v8 on random calls: colour, depth, ids and return value must be the same */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arm_neon.h>
typedef unsigned char u8; typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned long long u64;
static int f3d_skip;
static inline u8 *f3d_v3dx(u8 *rt) { return *(u8 **)(rt + 0x24000) + 0x34d000; }
#include "../f3d_v5.h"
#define F3D_NAME f3d_draw_v8
#include "../f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_draw_v8s
#define F3D_ST4
#include "../f3d_v8.h"
static u32 rn(void){ static u32 x=12345; x^=x<<13; x^=x>>17; x^=x<<5; return x; }
int main(void){
  static u32 cb[32*512+64],db[32*512+64],c[3][32*512+64],d[3][32*512+64]; static u8 ib[33*512],id[3][33*512]; static u32 e32[512]; u8*edge=(u8*)e32;
  static u8 poly[32],tc[64],tex[64*64]; static u32 tex32[64*64],pal[256];
  u8*rt=calloc(1,0x30000),*v=calloc(1,0x34e000); u32 it,bad[2]={0},cases[16]={0},full=0,px=0; *(u8**)(rt+0x24000)=v;
  for(it=0;it<60000;it++){
    u32 k,h=1+rn()%22,f5=(u32[]){14,10,15,11}[rn()&3],gour=f5==10||f5==11,al=f5==15||f5==11,easy=rn()&1; int ret[3];
    u32 tw=8u<<(rn()%4),th=8u<<(rn()%4),pald=rn()&1;
    for(k=0;k<64*64;k++){tex[k]=rn(); tex32[k]=(rn()&0x1f1f1f)|((easy||(rn()&7))?31u<<24:(rn()&31)<<24);}
    for(k=0;k<256;k++)pal[k]=(rn()&0x1f1f1f)|((easy||(rn()&7))?31u<<24:(rn()&31)<<24);
    *(unsigned short*)(poly+2)=rn()&15; *(u32*)(poly+4)=(rn()&~(31u<<16))|((rn()&3)?31u<<16:(rn()&31)<<16);
    *(u8**)(poly+12)=tc; *(u8**)(tc+12)=pald?tex:(u8*)tex32; *(u32**)(tc+16)=pal; *(unsigned short*)(tc+0x24)=tw;*(unsigned short*)(tc+0x26)=th;tc[0x2e]=pald;
    *(u32*)(v+0x34d040)=rn(); *(u32*)(v+0x34d044)=(rn()&1)?0:rn()&31;
    for(k=0;k<512;k++)e32[k]=rn();
    for(k=0;k<h;k++){ u32 n=(rn()%10==0)?0:1+rn()%((rn()&3)?40:300),x0=rn()%(512-n);
      s32 w0=rn()&0xffffff,w1=(rn()&3)?(s32)(rn()&0xffffff):w0; if(!w0)w0=1; if(w1<=0)w1=1;
      *(s32*)(edge+k*4)=w0;*(s32*)(edge+0xb0+k*4)=w1-w0; *(unsigned short*)(edge+1408+k*4)=x0;*(unsigned short*)(edge+1584+k*4)=n;
      *(unsigned short*)(edge+1760+k*4)=rn()%4;*(unsigned short*)(edge+1762+k*4)=rn()%4; px+=n; }
    for(k=0;k<32*512+64;k++){cb[k]=rn()&0x9f1f1f1f;db[k]=(rn()&0x3f000000)|((easy)?0xffffff:rn()&0xffffff);} for(k=0;k<sizeof ib;k++)ib[k]=rn()&63;
    for(k=0;k<3;k++){memcpy(c[k],cb,sizeof cb);memcpy(d[k],db,sizeof db);memcpy(id[k],ib,sizeof ib);
      ret[k]=(k==0?f3d_draw_v5:k==1?f3d_draw_v8:f3d_draw_v8s)(rt,edge,poly,h,c[k],d[k],gour,al,id[k]);}
    cases[f5]++;
    for(k=1;k<3;k++) if(!!ret[0]!=!!ret[k]||memcmp(c[0],c[k],sizeof cb)||memcmp(d[0],d[k],sizeof db)||memcmp(id[0],id[k],sizeof ib))bad[k-1]++;
  }
  printf("0e %u 0a %u 0f %u 0b %u, %u px: v8 diferentes %u, v8s diferentes %u\n",cases[14],cases[10],cases[15],cases[11],px,bad[0],bad[1]); return 0; }
