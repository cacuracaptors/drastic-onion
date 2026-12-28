/* light_test: light.h against the version that computes everything (Beta 5.4 to RC1), random values; then the time of each */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <arm_neon.h>
typedef unsigned char u8; typedef unsigned int u32; typedef int s32; typedef long long s64;
#define gl_light gl_light_old
static void gl_light(u8 *sp, unsigned short *out)
{
    u8 *g = *(u8 **)(sp + 0x10), *g9 = g + 0x9000;
    s32 *m = *(s32 **)(g9 + 0xa3c);
    u32 n = (u32)(*(u32 **)(sp + 0x44) - (u32 *)(g + 808)), mask = sp[0x1c], i, l;
    u32 *nrm = (u32 *)(g + 812);
    s32 *L = (s32 *)(g + 0x96b4);
    unsigned short *lc = (unsigned short *)(g + 0x9714);
    u8 *tab = g + 0x9890, usetab = g9[0xa96];
    uint32x4_t b0 = vdupq_n_u32(*(u32 *)(sp + 0x48)), b1 = vdupq_n_u32(*(u32 *)(sp + 0x4c)), b2 = vdupq_n_u32(*(u32 *)(sp + 0x50)),
               c31 = vdupq_n_u32(31);
    int32x4_t z = vdupq_n_s32(0);
    for (i = 0; i < n; i += 4) {
        int32x4_t v = vreinterpretq_s32_u32(vld1q_u32(nrm + i)), nx, ny, nz, X, Y, Zv;
        int32x2_t nxl, nxh, nyl, nyh, nzl, nzh;
        uint32x4_t ar = b0, ag = b1, ab = b2, o;
        unsigned short tmp[4];
        nx = vshrq_n_s32(vshlq_n_s32(v, 22), 22);
        ny = vshrq_n_s32(vshlq_n_s32(v, 12), 22);
        nz = vshrq_n_s32(vshlq_n_s32(v, 2), 22);
        nxl = vget_low_s32(nx); nxh = vget_high_s32(nx); nyl = vget_low_s32(ny); nyh = vget_high_s32(ny);
        nzl = vget_low_s32(nz); nzh = vget_high_s32(nz);
#define GLROWO(a, b, c) vcombine_s32(vshrn_n_s64(vmlal_n_s32(vmlal_n_s32(vmull_n_s32(nxl, m[a]), nyl, m[b]), nzl, m[c]), 12), \
                                    vshrn_n_s64(vmlal_n_s32(vmlal_n_s32(vmull_n_s32(nxh, m[a]), nyh, m[b]), nzh, m[c]), 12))
        X = GLROWO(0, 4, 8);
        Y = GLROWO(1, 5, 9);
        Zv = GLROWO(2, 6, 10);
        for (l = 0; l < 4; l++) {
            s32 *Ll = L + 3 * l;
            unsigned short *cl = lc + 3 * l;
            int32x4_t d, sp4, sq, spec;
            uint32x4_t neg;
            if (!((mask >> l) & 1))
                continue;
            d = vaddq_s32(vaddq_s32(vshrq_n_s32(vmulq_n_s32(Y, Ll[1]), 9), vshrq_n_s32(vmulq_n_s32(X, Ll[0]), 9)), vshrq_n_s32(vmulq_n_s32(Zv, Ll[2]), 9));
            d = vmaxq_s32(d, z);
            sp4 = vaddq_s32(vaddq_s32(vshrq_n_s32(vmulq_n_s32(Y, Ll[13]), 9), vshrq_n_s32(vmulq_n_s32(X, Ll[12]), 9)), vshrq_n_s32(vmulq_n_s32(Zv, Ll[14]), 9));
            neg = vcltq_s32(sp4, z);
            sq = vmulq_s32(sp4, sp4);
            if (usetab) {
                int32x4_t idx = vbicq_s32(vminq_s32(vshrq_n_s32(sq, 11), vdupq_n_s32(127)), vreinterpretq_s32_u32(neg));
                s32 t[4] __attribute__((aligned(16)));
                vst1q_s32(t, idx);
                t[0] = tab[t[0]] << 1; t[1] = tab[t[1]] << 1; t[2] = tab[t[2]] << 1; t[3] = tab[t[3]] << 1;
                spec = vld1q_s32(t);
            } else
                spec = vbicq_s32(vshrq_n_s32(sq, 9), vreinterpretq_s32_u32(neg));
            ar = vmlaq_n_u32(vmlaq_n_u32(ar, vreinterpretq_u32_s32(d), cl[0]), vreinterpretq_u32_s32(spec), cl[12]);
            ag = vmlaq_n_u32(vmlaq_n_u32(ag, vreinterpretq_u32_s32(d), cl[1]), vreinterpretq_u32_s32(spec), cl[13]);
            ab = vmlaq_n_u32(vmlaq_n_u32(ab, vreinterpretq_u32_s32(d), cl[2]), vreinterpretq_u32_s32(spec), cl[14]);
        }
        o = vorrq_u32(vorrq_u32(vminq_u32(vshrq_n_u32(ar, 14), c31), vshlq_n_u32(vminq_u32(vshrq_n_u32(ag, 14), c31), 5)),
                      vshlq_n_u32(vminq_u32(vshrq_n_u32(ab, 14), c31), 10));
        if (i + 4 <= n)
            vst1_u16(out + i, vmovn_u32(o));
        else {
            u32 k;
            vst1_u16(tmp, vmovn_u32(o));
            for (k = 0; i + k < n; k++)
                out[i + k] = tmp[k];
        }
    }
}
#undef gl_light
#include "../light.h"
#include "light3.h"
static u32 x = 99; static u32 rnd(void) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static s64 now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
static u8 G[0xa000] __attribute__((aligned(16))), sp[256] __attribute__((aligned(16)));
static s32 M[16];
static void fill(u32 n, int bigm, int spec, int lights)
{
    u32 i; unsigned short *lc = (unsigned short *)(G + 0x9714); s32 *L = (s32 *)(G + 0x96b4);
    for (i = 0; i < 40; i++) ((u32 *)(G + 812))[i] = rnd();
    for (i = 0; i < 16; i++) M[i] = bigm == 2 ? (s32)rnd() : bigm ? (s32)(rnd() % (1 << 21)) - (1 << 20) + (rnd() & 1) : (s32)(rnd() % 8193) - 4096;
    for (i = 0; i < 24; i++) L[i] = bigm == 2 ? (s32)rnd() : (s32)(rnd() & 1023) - 512;
    for (i = 0; i < 24; i++) lc[i] = (i >= 12 && !spec) || !(rnd() & 7) ? 0 : bigm == 2 ? rnd() : rnd() & 1023;
    if (!(rnd() & 7)) for (i = 0; i < 12; i++) lc[i] = 0;
    for (i = 0; i < 128; i++) G[0x9890 + i] = rnd();
    G[0x9a96] = bigm ? 0 : rnd() & 1;   /* (with absurd values both would read outside the table, as DraStic does) */
    *(u8 **)(sp + 0x10) = G; *(s32 **)(G + 0x9a3c) = M; *(u32 **)(sp + 0x44) = (u32 *)(G + 808) + n; sp[0x1c] = lights;
    for (i = 0; i < 3; i++) ((u32 *)(sp + 0x48))[i] = bigm == 2 ? rnd() : rnd() % (32 << 14);
}
int main(void)
{
    u32 k, bad = 0, i, N = 1000000; unsigned short a[48], b[48];
    for (k = 0; k < N; k++) {
        u32 n = 1 + rnd() % 36;
        fill(n, rnd() % 3, rnd() & 1, rnd() & 15);
        memset(a, 7, sizeof a); memset(b, 7, sizeof b);
        gl_light_old(sp, a); gl_light(sp, b);
        bad += memcmp(a, b, sizeof a) != 0; gl_light_3(sp, b); bad += memcmp(a, b, sizeof a) != 0;
    }
    printf("luz: %u chamadas, %u diferentes\n", N, bad);
    for (k = 0; k < 6; k++) {
        u32 li = k < 4 ? 1 : 15; s64 t0, t1, t2, t3; u32 n = (k & 1) ? 32 : 4;
        fill(n, 0, k >= 2, li); for (i = 0; i < 12; i++) ((unsigned short *)(G + 0x9714))[i] |= 1; G[0x9a96] = 0;
        t0 = now(); for (i = 0; i < 40000; i++) gl_light_old(sp, a); t1 = now(); for (i = 0; i < 40000; i++) gl_light(sp, b); t2 = now(); for (i = 0; i < 40000; i++) gl_light_3(sp, b); t3 = now();
        printf("%u luz(es), %u vertices, brilho %s: %lld -> %lld / %lld ns\n", li == 1 ? 1 : 4, n, k >= 2 ? "sim" : "nao", (t1 - t0) / 40000, (t2 - t1) / 40000, (t3 - t2) / 40000);
    }
    return 0;
}
