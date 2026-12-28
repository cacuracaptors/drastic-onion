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
        L2X_PUT(d, vshlq_n_u8(p.val[0], 2), vshlq_n_u8(q.val[0], 2), vshlq_n_u8(p.val[1], 2), vshlq_n_u8(q.val[1], 2),
                vshlq_n_u8(p.val[2], 2), vshlq_n_u8(q.val[2], 2));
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
        L2X_PUT(d, vbslq_u8(vp, vshlq_n_u8(p.val[0], 2), tr), vbslq_u8(vq, vshlq_n_u8(q.val[0], 2), tr),
                vbslq_u8(vp, vshlq_n_u8(p.val[1], 2), tg), vbslq_u8(vq, vshlq_n_u8(q.val[1], 2), tg),
                vbslq_u8(vp, vshlq_n_u8(p.val[2], 2), tb), vbslq_u8(vq, vshlq_n_u8(q.val[2], 2), tb));
        a += 64;
        b += 64;
        t += 16;
        m += 16;
        d += 128;
    } while (--n);
    return l2x_zero(bad);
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
            L2X_PUT(d, vshlq_n_u8(p.val[0], 2), vshlq_n_u8(q.val[0], 2), vshlq_n_u8(p.val[1], 2), vshlq_n_u8(q.val[1], 2),
                    vshlq_n_u8(p.val[2], 2), vshlq_n_u8(q.val[2], 2));
        } else {
            uint8x16_t mm = vld1q_u8(m + i), vp = vtstq_u8(p.val[3], p.val[3]), vq = vtstq_u8(q.val[3], q.val[3]),
                       tr = vld1q_u8(t + i), tg = vld1q_u8(t + 256 + i), tb = vld1q_u8(t + 512 + i);
            bad = vorrq_u8(bad, veorq_u8(p.val[3], vandq_u8(vp, k)));
            bad = vorrq_u8(bad, veorq_u8(q.val[3], vandq_u8(vq, k)));
            vp = vandq_u8(vp, mm);
            vq = vandq_u8(vq, mm);
            L2X_PUT(d, vbslq_u8(vp, vshlq_n_u8(p.val[0], 2), tr), vbslq_u8(vq, vshlq_n_u8(q.val[0], 2), tr),
                    vbslq_u8(vp, vshlq_n_u8(p.val[1], 2), tg), vbslq_u8(vq, vshlq_n_u8(q.val[1], 2), tg),
                    vbslq_u8(vp, vshlq_n_u8(p.val[2], 2), tb), vbslq_u8(vq, vshlq_n_u8(q.val[2], 2), tb));
        }
        a += 64;
        b += 64;
        d += 128;
    }
    return l2x_zero(bad);
}
