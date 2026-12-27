#include "planar.h"
static void patch(u32 a,void*b){}
static int l2x_mode; static u32 l2x_skip,l2x_full,l2x_mix,l2x_fall,l2x_other,l2x_chk,l2x_bad;
#define getenv(x) ((char*)0)
#include "/home/claude/drastic-onion/onion/line2x.h"
extern u32 dsfast_render_scanline_set_3d_visibility(u8*,const u32*); extern void dsfast_select_pixels_binary32(u8*,u8*,const u32*,const u8*);
extern void o_expand(u8*,const void*); extern void o_conv(u8*,u8*,u8*);
static long sc(long n,long a,long b,long c){register long r7 asm("r7")=n,r0 asm("r0")=a,r1 asm("r1")=b,r2 asm("r2")=c;asm volatile("svc 0":"+r"(r0):"r"(r7),"r"(r1),"r"(r2):"memory");return r0;}
static u32 now(void){long t[2];sc(263,1,(long)t,0);return (u32)t[0]*1000000u+(u32)t[1]/1000u;}
void *memcpy(void*d,const void*s,unsigned n){u8*a=d;const u8*b=s;while(n--)*a++=*b++;return d;}
static u32 g3[384*512+512] __attribute__((aligned(4096))),out[384*512+512] __attribute__((aligned(4096))),ref[1024];
static u8 pl[4][768] __attribute__((aligned(16))),T[768] __attribute__((aligned(16))),m8[256] __attribute__((aligned(16))),vis[32] __attribute__((aligned(16)));
static unsigned short u16l[256] __attribute__((aligned(16)));
static void pr(const char*s,u32 v){char b[64];int i=0,j;char t[12];while(s[i]){b[i]=s[i];i++;}j=0;do t[j++]='0'+v%10;while(v/=10);while(j)b[i++]=t[--j];b[i++]='\n';sc(4,1,(long)b,i);}
static u8 clr[600000];
void _start(void){u32 i,q,l,t,r,bad=0; asm volatile("bic sp,sp,#7");
 for(i=0;i<384*512;i++)g3[i]=((i*2654435761u)&0x3f3f3f)|((i&255)==255?0:31u<<24);
 for(i=0;i<256;i++){u16l[i]=(i*977)&0x7fff;l2x_m[i]=~0u;m8[i]=255;}
#define RUN(nm,code) {u32 best=~0u;for(r=0;r<12;r++){t=now();for(l=0;l<192;l++){const u32*p=g3+l*1024;u32*d=out+l*1024;code}t=now()-t;if(t<best)best=t;}pr(nm,best);}
 RUN("atual: visibilidade 4x (us/quadro) ",{for(q=0;q<4;q++)dsfast_render_scanline_set_3d_visibility(vis,p+q*256);})
 RUN("atual: separar 2D 4x ",{for(q=0;q<4;q++)o_expand(pl[q],u16l);})
 RUN("atual: juntar cores ",{o_conv(pl[0],pl[1],(u8*)d);o_conv(pl[2],pl[3],(u8*)(d+512));})
 RUN("atual: tudo ",{for(q=0;q<4;q++){dsfast_render_scanline_set_3d_visibility(vis,p+q*256);o_expand(pl[q],u16l);dsfast_select_pixels_binary32(pl[q],0,p+q*256,vis);}o_conv(pl[0],pl[1],(u8*)d);o_conv(pl[2],pl[3],(u8*)(d+512));})
 for(i=0;i<1024;i++)ref[i]=out[100*1024+i];
 RUN("lote de hoje: tentar tudo 3D ",{l2x_all(d,p);l2x_all(d+512,p+512);})
 for(i=0;i<256;i++)l2x_t[i]=0xff000000u;
 RUN("lote de hoje: mistura ",{l2x_mixed(d,p);l2x_mixed(d+512,p+512);})
 o_expand(T,u16l);for(i=0;i<768;i++)T[i]<<=2;
 RUN("novo: tudo 3D ",{p_all((u8*)d,(u8*)p);p_all((u8*)(d+512),(u8*)(p+512));})
 RUN("novo: mistura + 2D 1x ",{o_expand(T,u16l);for(i=0;i<768;i+=16)vst1q_u8(T+i,vshlq_n_u8(vld1q_u8(T+i),2));p_mixed((u8*)d,(u8*)p,T,m8);p_mixed((u8*)(d+512),(u8*)(p+512),T,m8);})
 for(i=0;i<1024;i++)bad+=ref[i]!=out[100*1024+i];
 pr("pixels diferentes ",bad); sc(1,0,0,0);}
