/* Opaque polygons with a texture whose rows have 8 pixels at most: 1.7 million in 50 s of Ultimate Spider-Man, with rows of 2.7 pixels on
   average, and 15 to 20% of the time of the drawing there, in GTA and in TrackMania. f3d_v8.h works in groups of 8 pixels and in 4
   passes with buffers in between; here it is groups of 4, in one pass, with the 4 bytes of each pixel together. The same numbers, bit by bit.
   F3D_KIND: 0 light at its full, 1 one colour, 2 several. f3d_tiny_: -1 = not one of these */
static inline __attribute__((always_inline)) int f3d_tiny_(u8 *rt, const u8 *edge, const u8 *poly, u32 height, u32 *color, u32 *depth, const int kind, const u32 pitch)
{
    static const u32 lane[8] __attribute__((aligned(16))) = { 0, 1, 2, 3, 4, 5, 6, 7 };
    static const float fl[8] __attribute__((aligned(16))) = { 0, 1, 2, 3, 4, 5, 6, 7 };
    static const s32 kk[4] = { 0, 1, 2, 3 }, kk2[4] = { 0, 1, 4, 9 };
    u32 attr = *(const u32 *)(poly + 4), pid = ((attr >> 24) & 63) << 24;
    int le = rt == f3d_le_rt[0] || rt == f3d_le_rt[1];
    const u8 *tc = *(u8 *const *)(poly + 0xc), *data = *(u8 *const *)(tc + 0xc), *x3 = f3d_v3dx(rt);
    u32 tw = *(const unsigned short *)(tc + 0x24), th = *(const unsigned short *)(tc + 0x26), paletted = tc[0x2e];
    const u32 *pal = *(u32 *const *)(tc + 0x10);
    u32 rep = *(const unsigned short *)(poly + 2) & 15, sm = (rep & 1) ? ((rep & 4) ? 2 : 1) : 0, tm = (rep & 2) ? ((rep & 8) ? 2 : 1) : 0;
    u32 emark = *(const u32 *)(x3 + 0x40) & 32, r;
    uint32x4_t m24 = vdupq_n_u32(0xffffff), vpid = vdupq_n_u32(pid), ar = vdupq_n_u32((u32)*(const u8 *)(x3 + 0x44) << 24 | 0xffffff),
               vf = vdupq_n_u32(attr & 0x8000 ? 0x80000000u : 0), any = vdupq_n_u32(0), vmark = vdupq_n_u32(0x40000000);
    int16x4_t wm1 = vdup_n_s16((short)(tw - 1)), hm1 = vdup_n_s16((short)(th - 1)), wb = vdup_n_s16((short)tw), hb = vdup_n_s16((short)th), z4 = vdup_n_s16(0);
    uint8x8_t L0 = vdup_n_u8(63), L1 = L0;
    u32 l_r = *(const unsigned short *)(edge + 0x420) >> 3 & 255, l_g = *(const unsigned short *)(edge + 0x422) >> 3 & 255, l_b = *(const unsigned short *)(edge + 0x582) >> 3 & 255,
        arw = (u32)*(const u8 *)(x3 + 0x44) << 24 | 0xffffff, fogw = attr & 0x8000 ? 0x80000000u : 0, done = 0;
    if (kind == 1)
        L0 = L1 = vreinterpret_u8_u32(vdup_n_u32(l_r | l_g << 8 | l_b << 16 | 63u << 24));
    for (r = 0; r < height; r++, color += pitch, depth += pitch, edge += 4) {
        u32 n = *(const unsigned short *)(edge + 1584), x0, k;
        s32 w0, dw;
        int32x4_t vw0, vdw, T = vdupq_n_s32(0), T1 = T;
        float32x4_t den = vdupq_n_f32(0), num = den, den1 = den, num1 = den;
        int para = 0;
        u32 *cp, *dp;
#ifdef F3D_TAHEAD      /* each row begins in another line of the cache: the ones of a row further down, asked for now */
        if (r + F3D_TAHEAD < height) {
            u32 xa = *(const unsigned short *)(edge + 1408 + F3D_TAHEAD * 4);
            __builtin_prefetch(depth + F3D_TAHEAD * pitch + xa);
            __builtin_prefetch(color + F3D_TAHEAD * pitch + xa, 1);
        }
#endif
        if (!n)
            continue;
        x0 = *(const unsigned short *)(edge + 1408);
        w0 = *(const s32 *)edge;
        dw = *(const s32 *)(edge + 0xb0);
        cp = color + x0;
        dp = depth + x0;
        if (n == 1) {        /* a third of the rows: the step along the row is 0, nothing for NEON to do */
            u32 z = *dp & 0xffffff, tx, dv, uv0, duv;
            s32 u, v, s, tt;
            if (le ? z < (u32)w0 : z <= (u32)w0)
                continue;
            uv0 = *(const u32 *)(edge + 704);
            duv = *(const u32 *)(edge + 880);
            u = (((s32)(short)uv0 << 15) + ((short)duv > 0 ? 0x400 : 0)) >> 19;
            v = (((s32)(short)(uv0 >> 16) << 15) + ((short)(duv >> 16) > 0 ? 0x400 : 0)) >> 19;
            s = sm == 0 ? (u < 0 ? 0 : u > (s32)tw - 1 ? (s32)tw - 1 : u) : (sm == 2 && (u & tw) ? ~u : u) & (s32)(tw - 1);
            tt = tm == 0 ? (v < 0 ? 0 : v > (s32)th - 1 ? (s32)th - 1 : v) : (tm == 2 && (v & th) ? ~v : v) & (s32)(th - 1);
            s += tt * (s32)tw;
            tx = paletted ? pal[data[s]] : ((const u32 *)data)[s];
            if (tx <= arw)
                continue;
            if (kind) {
                u32 cr = kind == 1 ? l_r : *(const unsigned short *)(edge + 1056) >> 3 & 255, cg = kind == 1 ? l_g : *(const unsigned short *)(edge + 1058) >> 3 & 255,
                    cb = kind == 1 ? l_b : *(const unsigned short *)(edge + 1410) >> 3 & 255, a = tx & 255, b = tx >> 8 & 255, c = tx >> 16 & 255;
                tx = (tx & 0xff000000) | ((cr + a + cr * a) >> 6 & 255) | ((cg + b + cg * b) >> 6 & 255) << 8 | ((cb + c + cb * c) >> 6 & 255) << 16;
            }
            dv = (u32)w0 | pid;
            if (emark && (*(const unsigned short *)(edge + 1760) || *(const unsigned short *)(edge + 1762) == 1))
                dv = (dv & 0xffffff) | 0x40000000 | pid;
            *cp = tx | fogw;
            *dp = dv;
            done = 1;
            continue;
        }
        vw0 = vdupq_n_s32(w0);
        vdw = vdupq_n_s32(dw);
        {
            float w0f = (float)w0, dwf = (float)dw;
            u32 wl = (u32)(dw < 0 ? w0 + dw : w0), ad = (u32)(dw < 0 ? -dw : dw);
            if (n >= 5 && (u64)ad * n <= wl) {
                float in = f3d_inv[n], C = dwf / (w0f + 0.5f * dwf);
                float32x2_t ab = vset_lane_f32(C * in * in, vdup_n_f32((1.0f - C) * in), 1);
                int32x2_t AB = vcvt_n_s32_f32(ab, 30);
                int32x4_t K = vld1q_s32(kk), K2 = vld1q_s32(kk2);
                para = 1;
                T = vmlaq_lane_s32(vmulq_lane_s32(K, AB, 0), K2, AB, 1);
                T1 = vaddq_s32(T, vaddq_s32(vaddq_s32(vshlq_n_s32(vdupq_lane_s32(AB, 0), 2), vshlq_n_s32(vdupq_lane_s32(AB, 1), 4)),
                                            vshlq_n_s32(vmulq_lane_s32(K, AB, 1), 3)));
            } else {
                float32x4_t ka = vld1q_f32(fl), vn = vdupq_n_f32((float)(s32)(w0 + dw) * (float)(s32)n), vd = vdupq_n_f32(dwf), vw = vdupq_n_f32(w0f);
                den = vmlsq_f32(vn, ka, vd);
                num = vmulq_f32(ka, vw);
                if (n > 4) {
                    ka = vld1q_f32(fl + 4);
                    den1 = vmlsq_f32(vn, ka, vd);
                    num1 = vmulq_f32(ka, vw);
                }
            }
        }
        for (k = 0; k < n; k += 4) {
            uint32x4_t D = vld1q_u32(dp + k), z = vandq_u32(D, m24), m, tx, dv, idx = vld1q_u32(lane + k);
            int32x4_t c, w;
            int16x4_t t, u, v, s, tt;
            uint32x2_t q;
            u32 a[4] __attribute__((aligned(16)));
            if (para)
                c = vshll_n_s16(vshrn_n_s32(k ? T1 : T, 15), 16);
            else {
                float32x4_t de = k ? den1 : den, e = vrecpeq_f32(de);
                e = vmulq_f32(e, vrecpsq_f32(e, de));
                if (n <= 4)
                    e = vmulq_f32(e, vrecpsq_f32(e, de));
                c = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(k ? num1 : num, e), 15), 16);
            }
            w = vaddq_s32(vqdmulhq_s32(vdw, c), vw0);
            m = le ? vcgeq_u32(z, vreinterpretq_u32_s32(w)) : vcgtq_u32(z, vreinterpretq_u32_s32(w));
            m = vandq_u32(m, vcltq_u32(idx, vdupq_n_u32(n)));
            q = vorr_u32(vget_low_u32(m), vget_high_u32(m));
            if (!vget_lane_u64(vreinterpret_u64_u32(q), 0))
                continue;
            {
                u32 uv0 = *(const u32 *)(edge + 704), duv = *(const u32 *)(edge + 880);
                s32 du = (short)duv, dvv = (short)(duv >> 16);
                t = vshrn_n_s32(c, 16);
                u = vshr_n_s16(vshrn_n_s32(vmlal_n_s16(vdupq_n_s32(((s32)(short)uv0 << 15) + (du > 0 ? 0x400 : 0)), t, (short)du), 16), 3);
                v = vshr_n_s16(vshrn_n_s32(vmlal_n_s16(vdupq_n_s32(((s32)(short)(uv0 >> 16) << 15) + (dvv > 0 ? 0x400 : 0)), t, (short)dvv), 16), 3);
            }
            s = sm == 0 ? vmin_s16(vmax_s16(u, z4), wm1) : sm == 1 ? vand_s16(u, wm1) : vand_s16(veor_s16(u, vreinterpret_s16_u16(vtst_s16(u, wb))), wm1);
            tt = tm == 0 ? vmin_s16(vmax_s16(v, z4), hm1) : tm == 1 ? vand_s16(v, hm1) : vand_s16(veor_s16(v, vreinterpret_s16_u16(vtst_s16(v, hb))), hm1);
            vst1q_u32(a, vandq_u32(m, vmlal_n_u16(vmovl_u16(vreinterpret_u16_s16(s)), vreinterpret_u16_s16(tt), (unsigned short)tw)));
            if (paletted) {
                a[0] = pal[data[a[0]]]; a[1] = pal[data[a[1]]]; a[2] = pal[data[a[2]]]; a[3] = pal[data[a[3]]];
            } else {
                const u32 *d32 = (const u32 *)data;
                a[0] = d32[a[0]]; a[1] = d32[a[1]]; a[2] = d32[a[2]]; a[3] = d32[a[3]];
            }
            tx = vld1q_u32(a);
            m = vandq_u32(m, vcgtq_u32(tx, ar));
            any = vorrq_u32(any, m);
            if (kind == 2) {     /* ((c << 15) + dc * t) >> 18, two pixels at once */
                u32 rg0 = *(const u32 *)(edge + 1056), drg = *(const u32 *)(edge + 1232);
                int16x4_t c0 = vreinterpret_s16_u64(vcreate_u64((u64)(504u << 16 | *(const unsigned short *)(edge + 1410)) << 32 | rg0)),
                          dc = vreinterpret_s16_u64(vcreate_u64((u64)*(const unsigned short *)(edge + 1586) << 32 | drg));
                int16x8_t C = vcombine_s16(c0, c0), dC = vcombine_s16(dc, dc);
                L0 = vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(C, vqdmulhq_s16(dC, vcombine_s16(vdup_lane_s16(t, 0), vdup_lane_s16(t, 1))))), 3);
                L1 = vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(C, vqdmulhq_s16(dC, vcombine_s16(vdup_lane_s16(t, 2), vdup_lane_s16(t, 3))))), 3);
            }
            if (kind) {          /* (the alpha goes through the same product with 63, which leaves it as it is) */
                uint8x8_t t0 = vreinterpret_u8_u32(vget_low_u32(tx)), t1 = vreinterpret_u8_u32(vget_high_u32(tx));
                t0 = vshrn_n_u16(vmlal_u8(vaddl_u8(L0, t0), L0, t0), 6);
                t1 = vshrn_n_u16(vmlal_u8(vaddl_u8(L1, t1), L1, t1), 6);
                tx = vreinterpretq_u32_u8(vcombine_u8(t0, t1));
            }
            dv = vorrq_u32(vreinterpretq_u32_s32(w), vpid);
            if (emark) {         /* edge marking: the first lo and the last hi pixels get 0x40 as the top byte */
                u32 lo = *(const unsigned short *)(edge + 1760), hi = *(const unsigned short *)(edge + 1762);
                uint32x4_t e = vorrq_u32(vcltq_u32(idx, vdupq_n_u32(lo)), vcgeq_u32(idx, vdupq_n_u32(hi <= n ? n - hi : n)));
                dv = vbslq_u32(e, vorrq_u32(vandq_u32(dv, m24), vorrq_u32(vmark, vpid)), dv);
            }
            vst1q_u32(cp + k, vbslq_u32(m, vorrq_u32(tx, vf), vld1q_u32(cp + k)));
            vst1q_u32(dp + k, vbslq_u32(m, dv, D));
        }
    }
    return done || (vgetq_lane_u32(any, 0) | vgetq_lane_u32(any, 1) | vgetq_lane_u32(any, 2) | vgetq_lane_u32(any, 3)) != 0;
}
HIDDEN int f3d_hand_small = 1;                /* by hand too (f3d_rows.S). TEST: DSFAST_HAND=0 off */
#ifndef F3D_TINY_ROW
#define F3D_TINY_ROW 7
#endif
#define F3D_TINY(name, kind, pitch) \
static __attribute__((noinline)) int name(u8 *rt, const u8 *edge, const u8 *poly, u32 height, u32 *color, u32 *depth) { return f3d_tiny_(rt, edge, poly, height, color, depth, kind, pitch); }
F3D_TINY(f3d_tiny_w, 0, 512) F3D_TINY(f3d_tiny_c, 1, 512) F3D_TINY(f3d_tiny_g, 2, 512)
F3D_TINY(f3d_tiny_wl, 0, 256) F3D_TINY(f3d_tiny_cl, 1, 256) F3D_TINY(f3d_tiny_gl, 2, 256)
HIDDEN int f3d_tiny(u8 *rt, const u8 *edge, const u8 *poly, u32 height, u32 *color, u32 *depth, int kind, int lo)
{
    typedef int (*fn)(u8 *, const u8 *, const u8 *, u32, u32 *, u32 *);
    static const fn f[2][3] = { { f3d_tiny_w, f3d_tiny_c, f3d_tiny_g }, { f3d_tiny_wl, f3d_tiny_cl, f3d_tiny_gl } };
    u32 r, sum = 0;
    if (*(const u32 *)(poly + 4) & 0x4000)       /* the "equal" test */
        return -1;
    for (r = 0; r < height; r++) {
        u32 n = *(const unsigned short *)(edge + 1584 + r * 4);
        if (n > 8)
            return -1;
        sum += n;
    }
    if (2 * sum > height * F3D_TINY_ROW)           /* (3.5 pixels in each row: f3d_fast.h is faster) */
        return -1;
    /* groups of 4 may reach past the end of the last row into a row of the other core (see f3d_v8.h) */
    if (*(const unsigned short *)(edge + 1408 + (height - 1) * 4) + 8u > 512u >> lo)
        return -1;
#ifndef F3D_TINY_C
    if (f3d_hand_small && (r = (u32)f3d_fast(rt, (u8 *)edge, (u8 *)poly, height, color, depth, kind, 0, lo, 0, 0, 0, 0, -1)) != ~0u)
        return (int)r;
#endif
    return f[lo][kind](rt, edge, poly, height, color, depth);
}
