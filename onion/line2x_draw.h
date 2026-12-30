/* 20. (line2x.h) one screen line of 512 pixels from its 2 quarters of 3D: a = even columns, a + 1024 = odd ones.
   Measured on the device (us per frame of 192 lines): DraStic 1610, this 1210 mixed and 960 all 3D; without the
   prefetch 2420: the 3D picture is not in the caches. */
#include <arm_neon.h>
#define L2X_PLD(p) __asm__ volatile("pld [%0, #64]" :: "r"(p))
#define L2X_PUT(d, r0, r1, g0, g1, b0, b1) do { \
        uint8x16x2_t zb = vzipq_u8(b0, b1), zg = vzipq_u8(g0, g1), zr = vzipq_u8(r0, r1); \
        uint8x16x4_t o; \
        o.val[0] = zb.val[0]; o.val[1] = zg.val[0]; o.val[2] = zr.val[0]; o.val[3] = vdupq_n_u8(255); \
        vst4q_u8(d, o); \
        o.val[0] = zb.val[1]; o.val[1] = zg.val[1]; o.val[2] = zr.val[1]; \
        vst4q_u8((d) + 64, o); \
    } while (0)
static inline int l2x_zero(uint8x16_t v)
{
    uint8x8_t r = vorr_u8(vget_low_u8(v), vget_high_u8(v));
    r = vpmax_u8(r, r);
    return !vget_lane_u32(vreinterpret_u32_u8(r), 0);
}
/* everything 3D and opaque; 0 = some pixel was not (the caller draws the line again) */
__attribute__((visibility("hidden"))) int dsfast_l2x_all(unsigned char *d, const unsigned char *a)
{
    const unsigned char *b = a + 1024;
    const uint8x16_t k = vdupq_n_u8(31);
    uint8x16_t bad = vdupq_n_u8(0);
    int n = 16;
    do {
        uint8x16x4_t p, q;
        L2X_PLD(a);
        L2X_PLD(b);
        p = vld4q_u8(a);
        q = vld4q_u8(b);
        bad = vorrq_u8(bad, vorrq_u8(veorq_u8(p.val[3], k), veorq_u8(q.val[3], k)));
        L2X_PUT(d, vqshlq_n_u8(p.val[0], 2), vqshlq_n_u8(q.val[0], 2), vqshlq_n_u8(p.val[1], 2), vqshlq_n_u8(q.val[1], 2),
                vqshlq_n_u8(p.val[2], 2), vqshlq_n_u8(q.val[2], 2));
        a += 64;
        b += 64;
        d += 128;
    } while (--n);
    return l2x_zero(bad);
}
/* 3D where it shows (m) and is there, the 2D (t: planes r, g, b) elsewhere; 0 = translucent 3D found */
__attribute__((visibility("hidden"))) int dsfast_l2x_mixed(unsigned char *d, const unsigned char *a,
                                                           const unsigned char *t, const unsigned char *m)
{
    const unsigned char *b = a + 1024;
    const uint8x16_t k = vdupq_n_u8(31);
    uint8x16_t bad = vdupq_n_u8(0);
    int n = 16;
    do {
        uint8x16x4_t p, q;
        uint8x16_t vp, vq, tr, tg, tb, mm = vld1q_u8(m);
        L2X_PLD(a);
        L2X_PLD(b);
        p = vld4q_u8(a);
        q = vld4q_u8(b);
        vp = vtstq_u8(p.val[3], p.val[3]);
        vq = vtstq_u8(q.val[3], q.val[3]);
        bad = vorrq_u8(bad, veorq_u8(p.val[3], vandq_u8(vp, k)));
        bad = vorrq_u8(bad, veorq_u8(q.val[3], vandq_u8(vq, k)));
        vp = vandq_u8(vp, mm);
        vq = vandq_u8(vq, mm);
        tr = vld1q_u8(t);
        tg = vld1q_u8(t + 256);
        tb = vld1q_u8(t + 512);
        L2X_PUT(d, vbslq_u8(vp, vqshlq_n_u8(p.val[0], 2), tr), vbslq_u8(vq, vqshlq_n_u8(q.val[0], 2), tr),
                vbslq_u8(vp, vqshlq_n_u8(p.val[1], 2), tg), vbslq_u8(vq, vqshlq_n_u8(q.val[1], 2), tg),
                vbslq_u8(vp, vqshlq_n_u8(p.val[2], 2), tb), vbslq_u8(vq, vqshlq_n_u8(q.val[2], 2), tb));
        a += 64;
        b += 64;
        t += 16;
        m += 16;
        d += 128;
    } while (--n);
    return l2x_zero(bad);
}
/* the same with translucent 3D: over a 2D pixel of the second layers of BLDCNT (t2) it is mixed as DraStic does, (3D * (a + 1)
   + 2D * (31 - a) + 16) / 32 with 6 bits per colour, 63 at most; over the others it counts as opaque. Returns whether there was any */
static inline uint8x16_t l2x_mix2(uint8x16_t a, uint8x16_t b, uint8x16_t ca, uint8x16_t cb)
{
    uint16x8_t l = vmlal_u8(vmull_u8(vget_low_u8(a), vget_low_u8(ca)), vget_low_u8(b), vget_low_u8(cb));
    uint16x8_t h = vmlal_u8(vmull_u8(vget_high_u8(a), vget_high_u8(ca)), vget_high_u8(b), vget_high_u8(cb));
    return vshlq_n_u8(vminq_u8(vcombine_u8(vrshrn_n_u16(l, 5), vrshrn_n_u16(h, 5)), vdupq_n_u8(63)), 2);
}
__attribute__((visibility("hidden"))) int dsfast_l2x_trans(unsigned char *d, const unsigned char *a, const unsigned char *t,
                                                           const unsigned char *m, const unsigned char *t2)
{
    const unsigned char *b = a + 1024;
    const uint8x16_t k = vdupq_n_u8(31), all = vdupq_n_u8(32), one = vdupq_n_u8(1);
    uint8x16_t any = vdupq_n_u8(0);
    int n = 16;
    do {
        uint8x16x4_t p, q;
        uint8x16_t vp, vq, ap, aq, bp, bq, tr, tg, tb, mm = vld1q_u8(m), tt = vld1q_u8(t2);
        L2X_PLD(a);
        L2X_PLD(b);
        p = vld4q_u8(a);
        q = vld4q_u8(b);
        vp = vandq_u8(vtstq_u8(p.val[3], p.val[3]), mm);
        vq = vandq_u8(vtstq_u8(q.val[3], q.val[3]), mm);
        any = vorrq_u8(any, vorrq_u8(vandq_u8(vp, veorq_u8(p.val[3], k)), vandq_u8(vq, veorq_u8(q.val[3], k))));
        ap = vandq_u8(vbslq_u8(tt, vaddq_u8(p.val[3], one), all), vp);
        aq = vandq_u8(vbslq_u8(tt, vaddq_u8(q.val[3], one), all), vq);
        bp = vsubq_u8(all, ap);
        bq = vsubq_u8(all, aq);
        tr = vshrq_n_u8(vld1q_u8(t), 2);
        tg = vshrq_n_u8(vld1q_u8(t + 256), 2);
        tb = vshrq_n_u8(vld1q_u8(t + 512), 2);
        L2X_PUT(d, l2x_mix2(p.val[0], tr, ap, bp), l2x_mix2(q.val[0], tr, aq, bq), l2x_mix2(p.val[1], tg, ap, bp),
                l2x_mix2(q.val[1], tg, aq, bq), l2x_mix2(p.val[2], tb, ap, bp), l2x_mix2(q.val[2], tb, aq, bq));
        a += 64;
        b += 64;
        t += 16;
        m += 16;
        t2 += 16;
        d += 128;
    } while (--n);
    return !l2x_zero(any);
}
/* a line where a colour effect mixes 2D layers, with the 3D over, under or between them. x: what goes with the 3D pixel, n: what is
   seen where there is none (3 planes of 6 bits each); m: the 3D is on top, t2: and over a second layer; c3, cx: how much of the
   3D and of x where it is not on top (of 32) */
static inline uint8x16_t l2x_mix3(uint8x16_t a, uint8x16_t b, uint8x16_t ca, uint8x16_t cb, uint8x16_t n, uint8x16_t v)
{
    uint16x8_t l = vmlal_u8(vmull_u8(vget_low_u8(a), vget_low_u8(ca)), vget_low_u8(b), vget_low_u8(cb));
    uint16x8_t h = vmlal_u8(vmull_u8(vget_high_u8(a), vget_high_u8(ca)), vget_high_u8(b), vget_high_u8(cb));
    return vshlq_n_u8(vbslq_u8(v, vminq_u8(vcombine_u8(vrshrn_n_u16(l, 5), vrshrn_n_u16(h, 5)), vdupq_n_u8(63)), n), 2);
}
/* Returns whether each quarter has translucent 3D anywhere, seen or not (bits 0 and 1): DraStic mixes some sprites otherwise then */
__attribute__((visibility("hidden"))) int dsfast_l2x_fx(unsigned char *d, const unsigned char *a, const unsigned char *x)
{
    const unsigned char *b = a + 1024;
    const uint8x16_t all = vdupq_n_u8(32), one = vdupq_n_u8(1), k = vdupq_n_u8(31);
    uint8x16_t ta = vdupq_n_u8(0), tb = ta;
    int i;
    for (i = 0; i < 256; i += 16, x += 16, a += 64, b += 64, d += 128) {
        uint8x16x4_t p, q;
        uint8x16_t vp, vq, ap, aq, bp, bq, m = vld1q_u8(x + 1536), t2 = vld1q_u8(x + 1792), c3 = vld1q_u8(x + 2048), cx = vld1q_u8(x + 2304);
        uint8x16_t xr = vld1q_u8(x), xg = vld1q_u8(x + 256), xb = vld1q_u8(x + 512), nr = vld1q_u8(x + 768), ng = vld1q_u8(x + 1024), nb = vld1q_u8(x + 1280);
        L2X_PLD(a);
        L2X_PLD(b);
        p = vld4q_u8(a);
        q = vld4q_u8(b);
        vp = vtstq_u8(p.val[3], p.val[3]);
        vq = vtstq_u8(q.val[3], q.val[3]);
        ta = vorrq_u8(ta, vandq_u8(vp, veorq_u8(p.val[3], k)));
        tb = vorrq_u8(tb, vandq_u8(vq, veorq_u8(q.val[3], k)));
        ap = vbslq_u8(t2, vaddq_u8(p.val[3], one), all);
        aq = vbslq_u8(t2, vaddq_u8(q.val[3], one), all);
        bp = vbslq_u8(m, vsubq_u8(all, ap), cx);
        bq = vbslq_u8(m, vsubq_u8(all, aq), cx);
        ap = vbslq_u8(m, ap, c3);
        aq = vbslq_u8(m, aq, c3);
        L2X_PUT(d, l2x_mix3(p.val[0], xr, ap, bp, nr, vp), l2x_mix3(q.val[0], xr, aq, bq, nr, vq), l2x_mix3(p.val[1], xg, ap, bp, ng, vp),
                l2x_mix3(q.val[1], xg, aq, bq, ng, vq), l2x_mix3(p.val[2], xb, ap, bp, nb, vp), l2x_mix3(q.val[2], xb, aq, bq, nb, vq));
    }
    return !l2x_zero(ta) | !l2x_zero(tb) << 1;
}
/* the same for a line of the 2D kept (keep2d.h): g has a bit for each 16 columns with no 2D over the 3D, which are drawn
   as if the 3D were there and opaque. 0 = in some place it was not: dsfast_l2x_mixed draws the line. */
__attribute__((visibility("hidden"))) int dsfast_l2x_runs(unsigned char *d, const unsigned char *a,
                                                          const unsigned char *t, const unsigned char *m, unsigned int g)
{
    const unsigned char *b = a + 1024;
    const uint8x16_t k = vdupq_n_u8(31);
    uint8x16_t bad = vdupq_n_u8(0);
    int i;
    for (i = 0; i < 256; i += 16, g >>= 1) {
        uint8x16x4_t p, q;
        L2X_PLD(a);
        L2X_PLD(b);
        p = vld4q_u8(a);
        q = vld4q_u8(b);
        if (g & 1) {
            bad = vorrq_u8(bad, vorrq_u8(veorq_u8(p.val[3], k), veorq_u8(q.val[3], k)));
            L2X_PUT(d, vqshlq_n_u8(p.val[0], 2), vqshlq_n_u8(q.val[0], 2), vqshlq_n_u8(p.val[1], 2), vqshlq_n_u8(q.val[1], 2),
                    vqshlq_n_u8(p.val[2], 2), vqshlq_n_u8(q.val[2], 2));
        } else {
            uint8x16_t mm = vld1q_u8(m + i), vp = vtstq_u8(p.val[3], p.val[3]), vq = vtstq_u8(q.val[3], q.val[3]),
                       tr = vld1q_u8(t + i), tg = vld1q_u8(t + 256 + i), tb = vld1q_u8(t + 512 + i);
            bad = vorrq_u8(bad, veorq_u8(p.val[3], vandq_u8(vp, k)));
            bad = vorrq_u8(bad, veorq_u8(q.val[3], vandq_u8(vq, k)));
            vp = vandq_u8(vp, mm);
            vq = vandq_u8(vq, mm);
            L2X_PUT(d, vbslq_u8(vp, vqshlq_n_u8(p.val[0], 2), tr), vbslq_u8(vq, vqshlq_n_u8(q.val[0], 2), tr),
                    vbslq_u8(vp, vqshlq_n_u8(p.val[1], 2), tg), vbslq_u8(vq, vqshlq_n_u8(q.val[1], 2), tg),
                    vbslq_u8(vp, vqshlq_n_u8(p.val[2], 2), tb), vbslq_u8(vq, vqshlq_n_u8(q.val[2], 2), tb));
        }
        a += 64;
        b += 64;
        d += 128;
    }
    return l2x_zero(bad);
}

/* display capture (the DS copies the picture to its video memory, 15 bits): a line of 512 x 2 as DraStic keeps it, the
   even columns of the upper line in lo, the other 3 quarters in hi */
__attribute__((visibility("hidden"))) void dsfast_l2x_cap(const unsigned char *d0, const unsigned char *d1, unsigned short *lo,
                                                          unsigned short *hi)
{
    const uint16x8_t one = vdupq_n_u16(0x8000);
    int i, k;
    for (i = 0; i < 256; i += 16, d0 += 128, d1 += 128)
        for (k = 0; k < 2; k++) {
            const unsigned char *d = k ? d1 : d0;
            uint8x16x4_t a = vld4q_u8(d), b = vld4q_u8(d + 64);
            uint8x16x2_t B = vuzpq_u8(a.val[0], b.val[0]), G = vuzpq_u8(a.val[1], b.val[1]), R = vuzpq_u8(a.val[2], b.val[2]);
            int q;
            for (q = 0; q < 2; q++) {
                uint8x16_t r = vshrq_n_u8(R.val[q], 3), g = vshrq_n_u8(G.val[q], 3), l = vshrq_n_u8(B.val[q], 3);
                uint16x8_t x = vorrq_u16(one, vmovl_u8(vget_low_u8(r))), y = vorrq_u16(one, vmovl_u8(vget_high_u8(r)));
                unsigned short *o = (k | q ? hi + (2 * k + q - 1) * 256 : lo) + i;
                x = vorrq_u16(x, vorrq_u16(vshll_n_u8(vget_low_u8(g), 5), vshlq_n_u16(vmovl_u8(vget_low_u8(l)), 10)));
                y = vorrq_u16(y, vorrq_u16(vshll_n_u8(vget_high_u8(g), 5), vshlq_n_u16(vmovl_u8(vget_high_u8(l)), 10)));
                vst1q_u16(o, x);
                vst1q_u16(o + 8, y);
            }
        }
}
