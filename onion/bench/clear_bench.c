#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <malloc.h>
#include <string.h>
typedef unsigned u32; typedef void F(u32*,u32,int);
F cA,cB,cC,cD,cE,cF; F*f[6]={cA,cB,cC,cD,cE,cF};
static double t(void){struct timespec a;clock_gettime(CLOCK_MONOTONIC,&a);return a.tv_sec*1e6+a.tv_nsec/1e3;}
int main(){u32*b=memalign(4096,1<<18),*x=memalign(4096,1<<20);int e,r,k,i;volatile u32 s=0;memset(x,1,1<<20);memset(b,0,1<<18);
 for(e=0;e<3;e++){int ev=e==0?0:e==1?65536:262144;
  for(r=0;r<3;r++){printf("outros %6d KB:",ev/1024);for(k=0;k<6;k++){double T=0;for(i=0;i<400;i++){u32 j;for(j=0;j<ev/4;j+=16)s+=x[j];double a=t();f[k](b,i,16384);f[k](b+16384,i+1,16384);T+=t()-a;}
   printf(" %c %6.1f",'A'+k,T/400);}printf(" us\n");}}
 return 0;}
