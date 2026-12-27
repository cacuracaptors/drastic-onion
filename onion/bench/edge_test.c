#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef unsigned char u8; typedef unsigned u32;
void ref_edge_identify_4x(u8*,const u32*,const u32*,const u32*,u32); void dsfast_edge_identify_4x(u8*,const u32*,const u32*,const u32*,u32);
void ref_edge_mark_4x(u32*,const u32*,const u8*,const u8*); void dsfast_edge_mark_4x(u32*,const u32*,const u8*,const u8*);
static u32 d[34*512] __attribute__((aligned(64))),c[34*512] __attribute__((aligned(64))),o1[512] __attribute__((aligned(64))),o2[512] __attribute__((aligned(64)));
static u8 e1[512] __attribute__((aligned(16))),e2[512] __attribute__((aligned(16))),tab[32] __attribute__((aligned(16)));
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static void gen(int rate){int x,y;for(y=0;y<34;y++){u32 id=rand()&63,z=rand()&0xffffff;for(x=0;x<512;x++){int nw=rate&&rand()%rate==0;if(nw){id=rand()%3?rand()&3:rand()&63;z=rand()%4?rand()&0xffffff:z;}
  d[y*512+x]=(z+(rand()&3))&0xffffff|((id|(nw||rand()%200==0?0x40:0)|(rand()%50==0?0x80:0))<<24);c[y*512+x]=rand()*2654435761u^rand();}}}
int main(int ac,char**av){int it,y,i,bad=0,edges=0,rates[]={0,300,60,18,8,3};for(i=0;i<32;i++)tab[i]=rand();
 for(it=0;it<(ac>1?0:900);it++){gen(rates[it%6]);u32 clr=rand()*7u;for(y=1;y<33;y++){
  ref_edge_identify_4x(e1,d+(y-1)*512,d+y*512,d+(y+1)*512,clr);dsfast_edge_identify_4x(e2,d+(y-1)*512,d+y*512,d+(y+1)*512,clr);
  for(i=0;i<512;i++){if((e1[i]<8||e2[i]<8)&&e1[i]!=e2[i])bad++;edges+=e1[i]<8;}
  ref_edge_mark_4x(o1,c+y*512,e1,tab);dsfast_edge_mark_4x(o2,c+y*512,e2,tab);if(memcmp(o1,o2,2048))bad++;}}
 printf("erros %d contornos %d\n",bad,edges);
 for(i=0;i<6;i++){double b[4]={1e9,1e9,1e9,1e9};int r;gen(rates[i]);for(r=0;r<60;r++){double t0=now(),t1,t2;
  for(y=1;y<33;y++)ref_edge_identify_4x(e1,d+(y-1)*512,d+y*512,d+(y+1)*512,0);t1=now();for(y=1;y<33;y++)ref_edge_mark_4x(o1,c+y*512,e1,tab);t2=now();
  if(t1-t0<b[0])b[0]=t1-t0;if(t2-t1<b[1])b[1]=t2-t1;t0=now();
  for(y=1;y<33;y++)dsfast_edge_identify_4x(e2,d+(y-1)*512,d+y*512,d+(y+1)*512,0);t1=now();for(y=1;y<33;y++)dsfast_edge_mark_4x(o2,c+y*512,e2,tab);t2=now();
  if(t1-t0<b[2])b[2]=t1-t0;if(t2-t1<b[3])b[3]=t2-t1;}
  printf("borda a cada %3d px: achar %.0f -> %.0f us, pintar %.0f -> %.0f us (12 faixas = 1 quadro: x12)\n",rates[i],b[0],b[2],b[1],b[3]);}
}
