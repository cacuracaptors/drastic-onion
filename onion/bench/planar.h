#include <arm_neon.h>
typedef unsigned char u8; typedef unsigned int u32;
/* 16 pixels of each of 2 quarters; T: 2D planes already <<2 (r,g,b 256 each); m: 256 bytes ff/00 */
static __attribute__((noinline)) int p_mixed(u8 *d, const u8 *a, const u8 *T, const u8 *m)
{
    const u8 *b=a+1024; const uint8x16_t k=vdupq_n_u8(31); uint8x16_t bad=vdupq_n_u8(0); int n=16; uint8x8_t r;
    do {
        uint8x16x4_t A=vld4q_u8(a),B=vld4q_u8(b),o; uint8x16_t va=vtstq_u8(A.val[3],A.val[3]),vb=vtstq_u8(B.val[3],B.val[3]),M=vld1q_u8(m),t; uint8x16x2_t z0,z1,z2;
        bad=vorrq_u8(bad,veorq_u8(A.val[3],vandq_u8(va,k))); bad=vorrq_u8(bad,veorq_u8(B.val[3],vandq_u8(vb,k)));
        va=vandq_u8(va,M); vb=vandq_u8(vb,M);
        t=vld1q_u8(T+512); z0=vzipq_u8(vbslq_u8(va,vshlq_n_u8(A.val[2],2),t),vbslq_u8(vb,vshlq_n_u8(B.val[2],2),t));
        t=vld1q_u8(T+256); z1=vzipq_u8(vbslq_u8(va,vshlq_n_u8(A.val[1],2),t),vbslq_u8(vb,vshlq_n_u8(B.val[1],2),t));
        t=vld1q_u8(T);     z2=vzipq_u8(vbslq_u8(va,vshlq_n_u8(A.val[0],2),t),vbslq_u8(vb,vshlq_n_u8(B.val[0],2),t));
        o.val[3]=vreinterpretq_u8_u32(vdupq_n_u32(255)); o.val[0]=z0.val[0];o.val[1]=z1.val[0];o.val[2]=z2.val[0]; vst4q_u8(d,o);
        o.val[0]=z0.val[1];o.val[1]=z1.val[1];o.val[2]=z2.val[1]; vst4q_u8(d+64,o);
        a+=64;b+=64;T+=16;m+=16;d+=128;
    } while(--n);
    r=vorr_u8(vget_low_u8(bad),vget_high_u8(bad)); r=vpmax_u8(r,r); return !vget_lane_u32(vreinterpret_u32_u8(r),0);
}
static __attribute__((noinline)) int p_all(u8 *d, const u8 *a)
{
    const u8 *b=a+1024; uint8x16_t lo=vdupq_n_u8(255),hi=vdupq_n_u8(0); int n=16; uint8x8_t r;
    do {
        uint8x16x4_t A=vld4q_u8(a),B=vld4q_u8(b),o; uint8x16x2_t z0,z1,z2;
        hi=vorrq_u8(hi,veorq_u8(A.val[3],vdupq_n_u8(31))); hi=vorrq_u8(hi,veorq_u8(B.val[3],vdupq_n_u8(31)));
        z0=vzipq_u8(vshlq_n_u8(A.val[2],2),vshlq_n_u8(B.val[2],2)); z1=vzipq_u8(vshlq_n_u8(A.val[1],2),vshlq_n_u8(B.val[1],2)); z2=vzipq_u8(vshlq_n_u8(A.val[0],2),vshlq_n_u8(B.val[0],2));
        o.val[3]=vreinterpretq_u8_u32(vdupq_n_u32(255)); o.val[0]=z0.val[0];o.val[1]=z1.val[0];o.val[2]=z2.val[0]; vst4q_u8(d,o);
        o.val[0]=z0.val[1];o.val[1]=z1.val[1];o.val[2]=z2.val[1]; vst4q_u8(d+64,o);
        a+=64;b+=64;d+=128;
    } while(--n);
    (void)lo; r=vorr_u8(vget_low_u8(hi),vget_high_u8(hi)); r=vpmax_u8(r,r); return !vget_lane_u32(vreinterpret_u32_u8(r),0);
}
