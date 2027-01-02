/* f3d_level.h x f3d_v8.h on random upright polygons: colour, depth, ids and return value must be the same (qemu-arm or the device) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include "../f3d_draw.c"
static u32 rn(void){ static u32 x=12345; x^=x<<13; x^=x>>17; x^=x<<5; return x; }
int main(int ac,char**av){ u32 it,N=ac>1?atoi(av[1]):20000,bad[4]={0},cnt[4]={0},k,r,px=0,badr=0;
  u8*m=mmap((void*)0x0aed0000,0x20000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0); if(m!=(u8*)0x0aed0000)return 1;
  for(k=1;k<=512;k++){((s32*)0x0aedf120)[k]=(1<<30)/k;((s32*)0x0aee0520)[k]=k==1?0x7fff0000:(s32)(0x80000000u/k);}
  f3d_v8_init();
  static u32 cb[33*512+64],db[33*512+64],c[2][33*512+64],d[2][33*512+64]; static u8 ib[34*512],id[2][34*512]; static u32 e32[512]; u8*edge=(u8*)e32;
  static u8 poly[32],tc[64],tex[128*128]; static u32 tex32[128*128],pal[256];
  u8*rt=calloc(1,0x30000),*v=calloc(1,0x34e000); *(u8**)(rt+0x24000)=v;
  for(it=0;it<N;it++){ u32 h=1+rn()%32,al=rn()&1,easy=rn()&1,mode=rn()%4,tw=8u<<(rn()%5),th=8u<<(rn()%5),pald=rn()&1,wv=1+rn()%0xfffffe,same=rn()&1; int ret[2];
    for(k=0;k<tw*th;k++){tex[k]=rn(); tex32[k]=(rn()&0x3f3f3f)|((easy||(rn()&7))?31u<<24:(rn()&31)<<24);}
    for(k=0;k<256;k++)pal[k]=(rn()&0x3f3f3f)|((easy||(rn()&7))?31u<<24:(rn()&31)<<24);
    *(unsigned short*)(poly+2)=rn()&15; *(u32*)(poly+4)=(rn()&~(31u<<16)&~0x30u)|((rn()&3)?31u<<16:(rn()&31)<<16);
    *(u8**)(poly+12)=tc; *(u8**)(tc+12)=pald?tex:(u8*)tex32; *(u32**)(tc+16)=pal; *(unsigned short*)(tc+0x24)=tw;*(unsigned short*)(tc+0x26)=th;tc[0x2e]=pald;
    *(u32*)(v+0x34d040)=rn()&~2u; *(u32*)(v+0x34d044)=(rn()&1)?0:rn()&31; f3d_le_rt[0]=(rn()&1)?rt:0;
    for(k=0;k<512;k++)e32[k]=rn();
    if(rn()&1)for(k=0;k<3;k++)*(unsigned short*)(edge+(k==0?0x420:k==1?0x422:0x582))=504+(rn()&7);   /* full light */
    { u32 n0=1+rn()%((rn()&3)?40:512),x0=rn()%(513-n0),u0=rn(),du=rn()&0xffff;
    for(k=0;k<h;k++){ u32 n=(rn()%16==0)?0:n0; if(!same){n=1+rn()%300;x0=rn()%(513-n);u0=rn();du=rn()&0xffff;}
      *(u32*)(edge+k*4)=mode==0||mode==2?1+rn()%0xfffffe:wv; *(u32*)(edge+0xb0+k*4)=0; *(u32*)(edge+0x160+k*4)=rn()&0xffffff; *(u32*)(edge+0x210+k*4)=0;
      *(unsigned short*)(edge+704+k*4)=u0; if(same&&(n0&1))*(unsigned short*)(edge+706+k*4)=(unsigned short)((u0>>16)+k*8);*(u32*)(edge+880+k*4)=du;
      *(unsigned short*)(edge+1408+k*4)=x0;*(unsigned short*)(edge+1584+k*4)=n;
      *(unsigned short*)(edge+1760+k*4)=rn()%4;*(unsigned short*)(edge+1762+k*4)=rn()%4; px+=n; } }
    for(k=0;k<33*512+64;k++){cb[k]=rn()&0x9f3f3f3f;db[k]=(rn()&0x3f000000)|((easy)?0xffffff:(rn()&3)?rn()&0xffffff:wv);} for(k=0;k<sizeof ib;k++)ib[k]=rn()&63;
    if(!f3d_is_level(edge,h,mode>=2,mode==3,mode==1||mode==3))badr++;
    for(k=0;k<2;k++){memcpy(c[k],cb,sizeof cb);memcpy(d[k],db,sizeof db);memcpy(id[k],ib,sizeof ib);
      if(k) ret[k]=f3d_level(rt,edge,poly,h,c[k],d[k],id[k],mode==1||mode==3?&wv:0,mode>=2,mode==1||mode==3,al,0);
      else ret[k]=mode==0?f3d_draw_v9(rt,edge,poly,h,c[k],d[k],0,al,id[k]):mode==1?f3d_ext_v9(rt,edge,poly,h,c[k],d[k],0,al,id[k],0,&wv):
        f3d_z(rt,edge,poly,h,c[k],d[k],0,al,id[k],mode==3?&wv:0,mode==3); }
    cnt[mode]++;
    if(!!ret[0]!=!!ret[1]||memcmp(c[0],c[1],sizeof cb)||memcmp(d[0],d[1],sizeof db)||memcmp(id[0],id[1],sizeof ib)){ if(!bad[mode]){ u32 q; for(q=0;q<33*512;q++)if(c[0][q]!=c[1][q]||d[0][q]!=d[1][q]||id[0][q]!=id[1][q]){printf("modo %u al %u lin %u x %u: cor %08x %08x prof %08x %08x id %u %u | n %u ret %d %d\n",mode,al,q>>9,q&511,c[0][q],c[1][q],d[0][q],d[1][q],id[0][q],id[1][q],*(unsigned short*)(edge+1584+(q>>9)*4),ret[0],ret[1]);break;} } bad[mode]++; }
  }
  printf("%u px, retos recusados %u; diferentes: W %u/%u, W unico %u/%u, Z %u/%u, Z unico %u/%u\n",px,badr,bad[0],cnt[0],bad[1],cnt[1],bad[2],cnt[2],bad[3],cnt[3]);
  { struct timespec a,b; u32 q,n=24,h=16,j; int al; for(al=0;al<2;al++) for(n=16;n<=256;n*=4){ for(k=0;k<512;k++)e32[k]=0; for(k=0;k<h;k++){*(u32*)(edge+k*4)=5000;*(u32*)(edge+704+k*4)=(k*8)<<16;*(u32*)(edge+880+k*4)=n*8;*(unsigned short*)(edge+1408+k*4)=40;*(unsigned short*)(edge+1584+k*4)=n;} 
    *(u32*)(poly+4)=31u<<16; *(unsigned short*)(poly+2)=3; tc[0x2e]=1; *(unsigned short*)(tc+0x24)=128;*(unsigned short*)(tc+0x26)=128;*(u8**)(tc+12)=tex; for(k=0;k<256;k++)pal[k]|=31u<<24; f3d_le_rt[0]=0; *(u32*)(v+0x34d044)=0;*(u32*)(v+0x34d040)=8;
    for(j=0;j<3;j++){ f3d_fulll=j==2; *(unsigned short*)(edge+0x420)=*(unsigned short*)(edge+0x422)=*(unsigned short*)(edge+0x582)=511; clock_gettime(1,&a); for(q=0;q<4000;q++){ for(r=0;r<h;r++){d[0][r*512+40]=0xffffff;} *(u32*)(edge)=5000; for(r=0;r<h*512;r+=4)if((r&511)>=40&&(r&511)<40+n)vst1q_u32(d[0]+r,vdupq_n_u32(0xffffff)); if(j)f3d_level(rt,edge,poly,h,c[0],d[0],id[0],0,0,0,al,0);else f3d_draw_v9(rt,edge,poly,h,c[0],d[0],0,al,id[0]); } clock_gettime(1,&b);
      printf("%s n %u alfa %d: %.1f ns por ponto\n",j==2?"luz cheia":j?"reto":"v9  ",n,al,((b.tv_sec-a.tv_sec)*1e9+(b.tv_nsec-a.tv_nsec))/4000.0/h/n);} } }
  return 0; }
