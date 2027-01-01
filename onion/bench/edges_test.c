/* f3d_edges.h and dsfast_spans_marks x DraStic's own functions (read from its file, argv[1]) on random polygons: the rows must
   be the same; then the time. qemu-arm or the device. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include "../f3d_draw.c"
typedef unsigned short u16;
void dsfast_spans_marks(u8*,int); void dsfast_edge_left(u8*,u8*,u8**,int,int,u32),dsfast_edge_right(u8*,u8*,u8**,int,int,u32);
typedef void (*efn)(u8*,u8*,u8**,int,int,u32); typedef void (*sfn)(u8*,int); typedef void (*mfn)(u8*,int,u32);
static u32 rn(void){ static u32 x=12345; x^=x<<13; x^=x>>17; x^=x<<5; return x; }
static double now(void){struct timespec t;clock_gettime(1,&t);return t.tv_sec*1e9+t.tv_nsec;}
static u8 A[4096] __attribute__((aligned(64))),B[4096] __attribute__((aligned(64))); static u8 vt[16*16] __attribute__((aligned(16)));
static void rows(u8*s,int n){u16*l=(u16*)(s+0x580),*r=(u16*)(s+0x630);int i;for(i=0;i<n;i++){u32 a=l[2*i],b=r[2*i],L=a&0x7fff,R=b&0x7fff;if(L>R){if(!(a&0x8200))L++;}else if(!(b&0x8200))R++;l[2*i]=L;r[2*i]=R;}}
static void strip(u8*s,int n){u16*l=(u16*)(s+0x580),*r=(u16*)(s+0x630);int i;for(i=0;i<n;i++){l[2*i]&=0x7fff;r[2*i]&=0x7fff;}}
/* a convex polygon: a chain of vertices down the left and another down the right */
static int poly_v(u8**p,int*top,int*bot,int hmax){int nl=1+rn()%3,nr=1+rn()%3,i,y0=rn()%380,H=1+rn()%hmax,k=0;if(y0+H>384)H=384-y0;
 int n=nl+nr,yl[4],yr[4]; int near1=rn()&1; u32 bw=1+rn()%0xfffff;
 yl[0]=yr[0]=y0;for(i=1;i<nl;i++)yl[i]=yl[i-1]+rn()%(y0+H-yl[i-1]+1);for(i=1;i<nr;i++)yr[i]=yr[i-1]+rn()%(y0+H-yr[i-1]+1);
 /* order: top, left ones down, bottom, right ones up */
 for(k=0;k<n;k++){u8*v=vt+16*k;int y=k==0?y0:k<nl?yl[k]:k==nl?y0+H:yr[n-k];
  *(int*)v=near1?bw+rn()%(bw/4+1):1+rn()%0xfffffe;*(u16*)(v+4)=(rn()&7)?rn()%513:(rn()&1)*512;*(u16*)(v+6)=y;*(u16*)(v+8)=rn();*(u16*)(v+10)=(rn()&3)?rn():rn()%3*0x7fff;*(u32*)(v+12)=rn();
  if(rn()%3==0&&k)*(u16*)(v+4)=*(u16*)(v-12);p[k]=v;} p[n]=p[0];
 {int b=y0/32*32; if(y0+H>b+32&&(rn()&1))b+=32; *top=b;*bot=b+32;} return n;}
static u32 cmp(int n,int off,int words,const char*w,u32*bad){int i;u32*a=(u32*)(A+off),*b=(u32*)(B+off);for(i=0;i<n*words;i++)if(a[i]!=b[i]){if(!*bad)printf("%s, +%x row %d: %08x %08x\n",w,off,i,a[i],b[i]);++*bad;return 1;}return 0;}
int main(int ac,char**av){u32 it,N=ac>2?atoi(av[2]):200000,bad[8]={0},np=0;int fd=open(av[1],O_RDONLY),i;u8*m=mmap((void*)0x08000000,0x2f00000,7,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
 if(m!=(u8*)0x08000000||fd<0)return 1; {u32 k=0,r;while(k<0x1498b4&&(r=pread(fd,m+k,0x1498b4-k,k))>0&&r<=0x1498b4)k+=r;} __builtin___clear_cache(m,m+0x1498b4);
 {u32*t=(u32*)0x0aedf120;for(i=1;i<4096;i++)t[i]=(1u<<30)/i;} f3d_pick(9);
 efn ol=(efn)0x0807066c,orr=(efn)0x08070990;sfn os=(sfn)0x080c4f88;mfn om=(mfn)0x080714d0;
 for(it=0;it<N;it++){u8*p[12];int top,bot,n=poly_v(p,&top,&bot,it&1?40:384),y0=*(u16*)(p[0]+6),ym=0,rown,mk=rn()&1;u32 attr=(rn()&1)?0:0x18,fl;
  for(i=0;i<n;i++)if(*(u16*)(p[i]+6)>ym)ym=*(u16*)(p[i]+6);
  for(i=0;i<1024;i++)((u32*)A)[i]=rn();memcpy(B,A,4096);
  fl=0;if(mk){top-=y0<top;bot+=1;if(top%32)fl|=1;if(ym>=bot)fl|=2;}
  if(bot>ym)bot=ym;
  rown=bot-(y0>top?y0:top);if(rown<=0)continue;np++;
  ol(A,A+0x6e0,p,top,bot,attr);orr(A+0xb0,A+0x6e0,p+n,top,bot,attr);
  dsfast_edge_left(B,B+0x6e0,p,top,bot,attr);dsfast_edge_right(B+0xb0,B+0x6e0,p+n,top,bot,attr);
  {int j,z=0;for(j=0;j<10;j++){if(attr&&(j==2||j==3))continue;z|=cmp(rown,j*0xb0,1,"edges",&bad[0]);} if(z)continue;}
  if(!mk){strip(A,rown);os(A,rown);os(B,rown);} else {rows(A,rown);os(A,rown);dsfast_spans_marks(B,rown);}
  {int j,z=0;for(j=0;j<10;j++){if(attr&&(j==2||j==3))continue;z|=cmp(rown,j*0xb0,1,"rows",&bad[1]);} if(z)continue;}
  if(mk){int k=(fl&1),nn=rown-k-(fl>>1&1);if(nn<=0)continue;memcpy(B,A,4096);
   /* (without a row above, DraStic reads the width of the second row: it must be there) */
   om(A+4*k,nn,fl);f3d_edge_marks(B+4*k,nn,fl);cmp(nn,0x6e0+4*k,1,"outlines",&bad[2]);
   if(memcmp(A,B,0x6e0))bad[3]++;}
 }
 printf("%u polygons: edges %u, rows %u, outlines %u, others %u different\n",np,bad[0],bad[1],bad[2],bad[3]);
 {int h;for(h=2;h<=32;h=h==2?4:h==4?8:h==8?13:h==13?20:h==20?32:40){double t[6]={0};int q,w,r;enum{K=64};static u8 V[K][256] __attribute__((aligned(16)));static u8*P[K][12];static int T[K],BB[K],C[K];
  for(q=0;q<K;){u8*p[12];int top,bot,n=poly_v(p,&top,&bot,h),ym=0,y0=*(u16*)(p[0]+6);if(n>4)continue;for(i=0;i<n;i++)if(*(u16*)(p[i]+6)>ym)ym=*(u16*)(p[i]+6);if(ym>top+32||y0<top||ym-y0<(h+1)/2)continue;memcpy(V[q],vt,256);for(i=0;i<=n;i++)P[q][i]=V[q]+(p[i]-vt);T[q]=top;BB[q]=ym<bot?ym:bot;C[q]=n|(ym-y0)<<8;q++;}
  for(r=0;r<60;r++)for(w=0;w<2;w++){double a=now();
   for(q=0;q<K;q++){int n=C[q]&255;if(w){dsfast_edge_left(B,B+0x6e0,P[q],T[q],BB[q],0);dsfast_edge_right(B+0xb0,B+0x6e0,P[q]+n,T[q],BB[q],0);}else{ol(A,A+0x6e0,P[q],T[q],BB[q],0);orr(A+0xb0,A+0x6e0,P[q]+n,T[q],BB[q],0);}}
   double b=now();for(q=0;q<K;q++){int n=C[q]>>8;if(w)dsfast_spans_marks(B,n);else{rows(A,n);os(A,n);}}
   double c=now();for(q=0;q<K;q++){int n=C[q]>>8;if(w)f3d_edge_marks(B,n,0);else om(A,n,0);} double d=now();
   if(r>5){t[w*3]+=b-a;t[w*3+1]+=c-b;t[w*3+2]+=d-c;}}
  printf("up to %2d rows, ns per polygon: edges %5.0f -> %5.0f | rows %4.0f -> %4.0f | outlines %4.0f -> %4.0f\n",h,t[0]/54/K,t[3]/54/K,t[1]/54/K,t[4]/54/K,t[2]/54/K,t[5]/54/K);}}
 return bad[0]+bad[1]+bad[2]>0;}
