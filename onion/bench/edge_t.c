/* outlines: old against new, 1) the same result, 2) time. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef unsigned u32; typedef unsigned char u8;
#define D(p) void p##dsfast_edge_mark_4x(u32*,const u32*,const u8*,const u8*); void p##dsfast_edge_identify_4x(u8*,const u32*,const u32*,const u32*,u32);
D(o_) D()
static u32 dep[34*512] __attribute__((aligned(128))), col[33*512] __attribute__((aligned(128))), oa[33*512] __attribute__((aligned(128))), ob[33*512] __attribute__((aligned(128)));
static u8 ia[512] __attribute__((aligned(16))), ib[512] __attribute__((aligned(16))), pal[32] __attribute__((aligned(16)));
static unsigned long long rs=88172645463325252ull; static u32 rn(void){rs^=rs<<13;rs^=rs>>7;rs^=rs<<17;return rs>>16;}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static void fill(int per1000,int noflag){int i;for(i=0;i<34*512;i++)dep[i]=noflag?(rn()&3)|0x05000000:0x05000000|(i/40%7);
 for(i=0;i<34*512;i++)if((int)(rn()%1000)<per1000)dep[i]=(rn()&0xff000003)|((rn()&1)?0x40000000:0);
 for(i=0;i<33*512;i++)col[i]=rn(); for(i=0;i<32;i++)pal[i]=rn();}
int main(int c,char**v){int k,y,n=c>1?atoi(v[1]):2000,bad=0,none=0;
 for(k=0;k<n;k++){int d[]={0,1,5,30,200,1000};fill(d[k%6],k&8);u32 cl=rn()&0x3f000003;
  for(y=1;y<33;y++){o_dsfast_edge_identify_4x(ia,dep+y*512-512+512,dep+y*512,dep+(y+1)*512-1024+512,cl);
   dsfast_edge_identify_4x(ib,dep+y*512-512+512,dep+y*512,dep+(y+1)*512-1024+512,cl);
   /* 32 pixels without an outline are only told by their first id (0xfe) */
   {int q,z;for(q=0;q<512;q+=32){if(ib[q]==0xfe){for(z=0;z<32;z++)if(ia[q+z]<8)bad++;none++;}else if(memcmp(ia+q,ib+q,32))bad++;}}
   if(k&1){int q;for(q=0;q<512;q++)if((q&31)&&rn()%50==0&&ib[q&~31]!=0xfe)ia[q]=ib[q]=rn();}
   memset(oa,1,2048);memset(ob,1,2048);
   o_dsfast_edge_mark_4x(oa,col+(y-1)*512,ia,pal);dsfast_edge_mark_4x(ob,col+(y-1)*512,ib,pal);
   if(memcmp(oa,ob,2048))bad++;}}
 printf("different: %d (groups without outlines %d)\n",bad,none);
 int ds[]={0,5,30,200};for(k=0;k<4;k++){fill(ds[k],0);int w,r;double t[4]={0};
  for(r=0;r<400;r++)for(w=0;w<2;w++){double a=now();
   for(y=1;y<32;y++){(w?dsfast_edge_identify_4x:o_dsfast_edge_identify_4x)(ia,dep+y*512-512,dep+y*512,dep+y*512+512,7);
    (w?dsfast_edge_mark_4x:o_dsfast_edge_mark_4x)(oa+(y-1)*512,col+y*512,ia,pal);}
   t[w]+=now()-a;}
  printf("outline points %d/1000: %.1f -> %.1f us a strip\n",ds[k],t[0]/400,t[1]/400);}
 return bad!=0;}
