/* f3d_tiny.h x the usual functions on random small polygons: colour, depth and return value must be the same; then the time (qemu-arm or the device) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include "../f3d_draw.c"
static u32 rn(void){ static u32 x=12345; x^=x<<13; x^=x>>17; x^=x<<5; return x; }
static double now(void){struct timespec t;clock_gettime(1,&t);return t.tv_sec*1e9+t.tv_nsec;}
static u32 e32[512],cb[33*512+64] __attribute__((aligned(64))),db[33*512+64] __attribute__((aligned(64))),c[2][33*512+64] __attribute__((aligned(64))),d[2][33*512+64] __attribute__((aligned(64)));
static u8 poly[32],tc[64],tex[128*128],ids[34*512]; static u32 tex32[128*128],pal[256];
int main(int ac,char**av){ u32 it,N=ac>1?atoi(av[1]):20000,bad[3]={0},cnt[3]={0},no=0,k,drawn=0; u8*edge=(u8*)e32;
  u8*m=mmap((void*)0x0aed0000,0x20000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0); if(m!=(u8*)0x0aed0000)return 1;
  f3d_pick(9);
  u8*rt=calloc(1,0x30000),*v=calloc(1,0x34e000); *(u8**)(rt+0x24000)=v;
  for(it=0;it<N;it++){ u32 h=1+rn()%32,kind=rn()%3,tw=8u<<(rn()%5),th=8u<<(rn()%5),pald=rn()&1,lo=rn()&1,W=512>>lo,easy=rn()&1,big=rn()&1; int ret[2];
    for(k=0;k<tw*th;k++){tex[k]=rn(); tex32[k]=(rn()&0x3f3f3f)|((easy||(rn()&7))?31u<<24:(rn()&31)<<24);}
    for(k=0;k<256;k++)pal[k]=(rn()&0x3f3f3f)|((easy||(rn()&7))?31u<<24:(rn()&31)<<24);
    *(unsigned short*)(poly+2)=rn()&15; *(u32*)(poly+4)=(rn()&~0x1f4030u)|0x1f0000;
    *(u8**)(poly+12)=tc; *(u8**)(tc+12)=pald?tex:(u8*)tex32; *(u32**)(tc+16)=pal; *(unsigned short*)(tc+0x24)=tw;*(unsigned short*)(tc+0x26)=th;tc[0x2e]=pald;
    *(u32*)(v+0x34d040)=rn(); *(u32*)(v+0x34d044)=(rn()&1)?0:rn()&31; f3d_le_rt[0]=(rn()&1)?rt:0;
    for(k=0;k<512;k++)e32[k]=rn();
    if(kind<2)for(k=0;k<3;k++)*(unsigned short*)(edge+(k==0?0x420:k==1?0x422:0x582))=kind?rn()&511:504+(rn()&7);
    for(k=0;k<h;k++){ u32 n=(rn()%8==0)?0:1+rn()%8,x0=rn()%(W-8+1); s32 w0=1+rn()%0xfffffe,w1=big?1+rn()%0xfffffe:w0+(s32)(rn()%(w0/8+2))-(s32)(w0/16);
      if(w1<1)w1=1; if(w1>0xffffff)w1=0xffffff;
      *(s32*)(edge+k*4)=w0;*(s32*)(edge+0xb0+k*4)=w1-w0;
      *(unsigned short*)(edge+1408+k*4)=x0;*(unsigned short*)(edge+1584+k*4)=n;
      *(unsigned short*)(edge+1760+k*4)=rn()%4;*(unsigned short*)(edge+1762+k*4)=rn()%10;
      if(kind==2){ for(u32 q=0;q<3;q++){ u32 a=rn()&511,b=rn()&511,A=q==0?1056:q==1?1058:1410,B=q==0?1232:q==1?1234:1586; *(unsigned short*)(edge+A+k*4)=a; *(unsigned short*)(edge+B+k*4)=(unsigned short)(b-a); } } }
    for(k=0;k<33*512+64;k++){cb[k]=rn()&0x9f3f3f3f;db[k]=(rn()&0x3f000000)|((easy)?0xffffff:rn()&0xffffff);}
    for(k=0;k<2;k++){memcpy(c[k],cb,sizeof cb);memcpy(d[k],db,sizeof db);}
    ret[0]=(kind==0?f3d_wpick(9,lo):f3d_litpick(kind==2,0,lo))(rt,edge,poly,h,c[0],d[0],kind==2,0,ids);
    ret[1]=f3d_tiny(rt,edge,poly,h,c[1],d[1],kind,lo);
    if(ret[1]<0){no++;continue;} cnt[kind]++; drawn+=!!ret[1];
    if(!!ret[0]!=!!ret[1]||memcmp(c[0],c[1],sizeof cb)||memcmp(d[0],d[1],sizeof db)){ if(!bad[kind]){u32 q;for(q=0;q<33*512;q++)if(c[0][q]!=c[1][q]||d[0][q]!=d[1][q]){u32 y=q/W;printf("tipo %u lin %u x %u: cor %08x %08x prof %08x %08x | x0 %u n %u ret %d %d\n",kind,y,q%W,c[0][q],c[1][q],d[0][q],d[1][q],*(unsigned short*)(edge+1408+y*4),*(unsigned short*)(edge+1584+y*4),ret[0],ret[1]);break;}} bad[kind]++; }
  }
  printf("different: full light %u/%u, one colour %u/%u, several %u/%u; refused %u, with something drawn %u\n",bad[0],cnt[0],bad[1],cnt[1],bad[2],cnt[2],no,drawn);
  { u32 kind,n,j,q,y; *(u32*)(poly+4)=31u<<16; *(unsigned short*)(poly+2)=3; tc[0x2e]=1; *(unsigned short*)(tc+0x24)=64;*(unsigned short*)(tc+0x26)=64;*(u8**)(tc+12)=tex; for(k=0;k<256;k++)pal[k]|=31u<<24; f3d_le_rt[0]=0; *(u32*)(v+0x34d044)=0;*(u32*)(v+0x34d040)=8;
    for(kind=0;kind<3;kind++)for(n=1;n<=8;n=n==1?3:n==3?8:9){ double t[2]; for(j=0;j<2;j++){ double a=now(); for(q=0;q<40000;q++){ u32 X=(q*37)%500,Y=(q*7)%22,h=10; for(y=0;y<h;y++){*(unsigned short*)(edge+1408+y*4)=X;*(unsigned short*)(edge+1584+y*4)=n;*(s32*)(edge+y*4)=5000+(q&1023);*(s32*)(edge+0xb0+y*4)=300;*(u32*)(edge+704+y*4)=(y*16)<<16|(q&255);*(u32*)(edge+880+y*4)=n*16;
            u32*p=d[0]+(Y+y)*512+X; for(k=0;k<n;k++)p[k]=(q&3)?0xffffff:0; }
          if(j)f3d_tiny(rt,edge,poly,h,c[0]+Y*512,d[0]+Y*512,kind,0);else (kind==0?f3d_wpick(9,0):f3d_litpick(kind==2,0,0))(rt,edge,poly,h,c[0]+Y*512,d[0]+Y*512,kind==2,0,ids); } t[j]=(now()-a)/40000; }
      printf("kind %u, rows of %u: %.0f -> %.0f ns a polygon of 10 rows\n",kind,n,t[0],t[1]); } }
  return bad[0]+bad[1]+bad[2]!=0; }
