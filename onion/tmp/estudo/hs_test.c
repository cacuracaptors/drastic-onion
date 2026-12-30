#include <arm_neon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef unsigned char u8; typedef unsigned int u32;
#define HID_TIE(w) (((w) >> 13) + 16)
#define HID_MAX 512
#include "hsort.h"
struct hbox { unsigned short x0, x1, y0, y1; u32 w0, w1; };
static struct hbox bx[512]; static u8 fx[512];
static void velho(int n,unsigned short*ord,u8*flag,u32*held,u32*moved){u32 i,start=0;for(i=0;i<n;i++){struct hbox*a=&bx[i];u32 k,top;flag[i]=0;ord[i]=i;if(fx[i]){start=i+1;continue;}
 for(k=i;k>start;k--){u32 q=ord[k-1];const struct hbox*b=&bx[q];if(b->w0<=a->w0)break;if(b->w0<=a->w1+HID_TIE(a->w1)&&b->x0<=a->x1+1&&a->x0<=b->x1+1&&b->y0<=a->y1+1&&a->y0<=b->y1+1){if(flag[q]&2){++*held;break;}flag[q]|=1;}ord[k]=q;}
 ord[k]=i;*moved+=k!=i;for(top=k;top>0;top--){const struct hbox*b=&bx[ord[top-1]];if(b->w0<=a->w1+HID_TIE(a->w1)&&a->w0<=b->w1+HID_TIE(b->w1)&&b->x0<=a->x1+1&&a->x0<=b->x1+1&&b->y0<=a->y1+1&&a->y0<=b->y1+1){flag[i]|=2;break;}}}}
static struct hsoa S;
static void novo(int n,unsigned short*ord,u8*flag,u32*held,u32*moved){u32 i,start=0;struct{int x;}z;for(i=0;i<n;i++){
 u32 a1=bx[i].w1+HID_TIE(bx[i].w1);unsigned short x0=bx[i].x0,x1=bx[i].x1+1,y0=bx[i].y0,y1=bx[i].y1+1;
 S.x0[i]=x0;S.x1[i]=x1;S.y0[i]=y0;S.y1[i]=y1;S.w0[i]=bx[i].w0;S.w1[i]=a1;
 if(fx[i]){S.rank[i]=i;S.flag[i]=0;start=i+1;continue;}hid_place(&S,i,start,held,moved);
 S.x0[i]=x0;S.w0[i]=bx[i].w0;}
 for(i=0;i<n;i++){ord[S.rank[i]]=i;flag[i]=S.flag[i];}}
static u32 rn(void){return (u32)rand()<<16^(u32)rand();}
static double now(void){struct timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
int main(int c,char**v){int t,i,bad=0,N=c>1?300:4000;double a=0,b=0;for(t=0;t<N;t++){int n=c>1?133:1+rn()%512;u32 r=rn();for(i=0;i<n;i++){int w=1+rn()%(r&1?40:200),h=1+rn()%32;bx[i].x0=rn()%512;bx[i].x1=bx[i].x0+w;bx[i].y0=rn()%32;bx[i].y1=bx[i].y0+h;bx[i].w0=0x1000+rn()%(r&2?0x4000:0x400000);bx[i].w1=bx[i].w0+rn()%(r&4?0x100:0x20000);fx[i]=(r&8)&&rn()%20==0;}
 static unsigned short o1[512],o2[512];static u8 f1[512],f2[512];u32 h1=0,h2=0,m1=0,m2=0;double q=now();velho(n,o1,f1,&h1,&m1);a+=now()-q;q=now();novo(n,o2,f2,&h2,&m2);b+=now()-q;
 if(memcmp(o1,o2,n*2)||memcmp(f1,f2,n)||h1!=h2||m1!=m2)bad++;}printf("diferentes %d de %d | atual %.1f us, nova %.1f us por faixa\n",bad,N,a/N,b/N);return 0;}
