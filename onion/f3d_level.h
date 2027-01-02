/* Upright polygons: textured, of one colour, with the same depth and the same line of the texture along each row. They are the
   sprites and backgrounds of the 2D games made of polygons (New Super Mario Bros, Mario & Luigi, Castlevania): 60 to 100% of
   their pixels, and almost none in the other games. The columns of the texture are worked out once for all the rows of the same
   width, the depth is one number for each row, and everything is done in one pass. Same pixels as f3d_v8.h.
   wc: one W for the whole polygon; zmode: depth by Z (zc: one for the whole polygon); wconst: W is constant (equal steps).
   white: full light and not translucent, the colour of the texture goes as it is (the products below give the same number).
   In high resolution a line of the texture is on two rows or more, so the colours of a row (texel and light, sh) are kept for the next
   ones: cls says of each group of 8 pixels 1 nothing to draw, 2 mixed, 3 all opaque. f3d_level_row (f3d_rows.S) draws the row.
   f3d_level: -1 = the polygon is not one of these */
struct f3d_lv {                              /* (the places are known to f3d_rows.S) */
    u32 *dp, *cp;
    const u32 *sh;
    const u8 *cls;
    u8 *mk;
    u32 n, alpha, le, any, pad;
    u32 w, arw, fogw, dn;
    u8 tail[8];
} __attribute__((aligned(8)));
typedef char f3d_lv_size[sizeof(struct f3d_lv) == 64 ? 1 : -1];
extern u32 f3d_level_row(struct f3d_lv *) HIDDEN;
HIDDEN int f3d_fulll = 1;                    /* TEST: DSFAST_WHITE=0 off */
static int f3d_is_level(const u8 *edge, u32 height, int zmode, int flatz, int wconst)
{
    u32 r;
    for (r = 0; r < height; r++) {
        const u8 *e = edge + r * 4;
        if (!*(const unsigned short *)(e + 1584))
            continue;
        if (*(const unsigned short *)(e + 882) || (!wconst && *(const u32 *)(e + 0xb0)) || (zmode && !flatz && *(const u32 *)(e + 0x210)))
            return 0;
    }
    return 1;
}
static inline __attribute__((always_inline)) int f3d_level_(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, u8 *ids,
                                                            const u32 *wc, int zmode, int wconst, const int alpha, const u32 pitch, const int white)
{
    u32 attr = *(u32 *)(poly + 4), pid = ((attr >> 24) & 63) << 24, pa = (attr >> 16) & 31, fog = attr & 0x8000, eq = attr & 0x4000;
    int le = !alpha && (rt == f3d_le_rt[0] || rt == f3d_le_rt[1]);
    u8 *tc = *(u8 **)(poly + 0xc);
    u32 tw = *(unsigned short *)(tc + 0x24), th = *(unsigned short *)(tc + 0x26), *pal = *(u32 **)(tc + 0x10), paletted = tc[0x2e];
    u8 *data = *(u8 **)(tc + 0xc);
    u32 rep = *(unsigned short *)(poly + 2) & 15, sm = (rep & 1) ? ((rep & 4) ? 2 : 1) : 0, tm = (rep & 2) ? ((rep & 8) ? 2 : 1) : 0;
    u32 ctl = *(u32 *)(f3d_v3dx(rt) + 0x40), emark = alpha ? 0 : ctl & 32, blend = ctl & 8, dbit = attr & 0x800;
    uint8x8_t any8 = vdup_n_u8(0), v1f = vdup_n_u8(31), v80 = vdup_n_u8(0x80), vpid8 = vdup_n_u8((u8)(pid >> 24)), vz8 = vdup_n_u8(0);
    uint8x8_t vcr = vdup_n_u8((u8)(*(unsigned short *)(edge + 0x420) >> 3)), vcg = vdup_n_u8((u8)(*(unsigned short *)(edge + 0x422) >> 3)),
              vcb = vdup_n_u8((u8)(*(unsigned short *)(edge + 0x582) >> 3)), vpa = vdup_n_u8((u8)pa);
    uint8x8_t vc4 = vreinterpret_u8_u32(vdup_n_u32((*(unsigned short *)(edge + 0x420) >> 3 & 255) | (*(unsigned short *)(edge + 0x422) >> 3 & 255) << 8 |
                                                   (*(unsigned short *)(edge + 0x582) >> 3 & 255) << 16 | 63u << 24));
    uint32x4_t m24 = vdupq_n_u32(0xffffff), c100 = vdupq_n_u32(0x100), vaw = vdupq_n_u32((*(u32 *)(f3d_v3dx(rt) + 0x44) << 24) | 0xffffff),
               vfw = vdupq_n_u32(fog ? 0x80000000u : 0), vow = vdupq_n_u32(0x1effffff);
    static const u8 tail[16] = { 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0 };
    unsigned short sc[520] __attribute__((aligned(16)));
    u32 sh[528] __attribute__((aligned(16)));
    u8 mk[528], cls[72];
    struct f3d_lv lv;
    u32 r, anyfull = 0, sn = 0, su = 0, sdu = 0;
    s32 stt = -1;
    u32 ec[528] __attribute__((aligned(16))), ed[528] __attribute__((aligned(16))), en = 0, *ecp = 0, *edp = 0;
    u8 ei[528] __attribute__((aligned(16))), *eip = 0;
    lv.alpha = (u32)alpha;
    lv.le = (u32)le;
    lv.any = 0;
    lv.arw = vgetq_lane_u32(vaw, 0);
    lv.fogw = fog ? 0x80000000u : 0;
    for (r = 0; r < height; r++, color += pitch, depth += pitch, ids += pitch) {
        const u8 *e = edge + r * 4;
        u32 x0 = *(const unsigned short *)(e + 1408), n = *(const unsigned short *)(e + 1584), k, last;
        u32 w = wc ? *wc : *(const u32 *)(e + (zmode ? 0x160 : 0)), uv0 = *(const u32 *)(e + 704), dn = w | pid;
        s32 du = *(const short *)(e + 880), v = (short)(uv0 >> 16) >> 4, tt;
        u32 *cp = color + x0, *dp = depth + x0;
        u8 *ip = ids + x0;
        const u8 *row;
        uint32x4_t vw = vdupq_n_u32(w), vdn = vdupq_n_u32(dn);
        if (!n)
            continue;
        if (r == height - 1 && x0 + ((n + 7) & ~7u) > pitch) {    /* (see f3d_v8.h) */
            en = n;
            ecp = cp; edp = dp; eip = ip;
            for (k = 0; k < n; k += 4) {
                vst1q_u32(ec + k, vld1q_u32(cp + k));
                vst1q_u32(ed + k, vld1q_u32(dp + k));
            }
            if (alpha)
                for (k = 0; k < n; k += 8)
                    vst1_u8(ei + k, vld1_u8(ip + k));
            cp = ec; dp = ed; ip = ei;
        }
        if (n < 5 || n != sn || su != (uv0 & 0xffff) || sdu != (u32)du) {    /* the columns of the texture */
            int32x4_t vU0 = vdupq_n_s32(((s32)(short)uv0 << 15) + (du > 0 ? 0x400 : 0)), T0, T1, D, hi;
            int16x4_t vdu = vdup_n_s16((short)du);
            int16x8_t wm1 = vdupq_n_s16((short)(tw - 1)), wb = vdupq_n_s16((short)tw), z16 = vdupq_n_s16(0), t, u, s;
            static const s32 kk[4] = { 0, 1, 2, 3 };
            static const float k0[4] = { 0, 1, 2, 3 };
            sn = n; su = uv0 & 0xffff; sdu = (u32)du;
            stt = -1;
            hi = vdupq_n_s32(0);
            if (wconst) {
                s32 st = ((const s32 *)F3D_STEPS)[n];
                T0 = vmulq_n_s32(vld1q_s32(kk), st); T1 = vaddq_s32(T0, vdupq_n_s32(4 * st)); D = vdupq_n_s32(8 * st);
            } else if (n >= 5) {
                s32 A = vget_lane_s32(vcvt_n_s32_f32(vdup_n_f32(f3d_inv[n]), 30), 0) * 2;
                T0 = vmulq_n_s32(vld1q_s32(kk), A); T1 = vaddq_s32(T0, vdupq_n_s32(4 * A)); D = vdupq_n_s32(8 * A);
            } else {
                float w0f = (float)*(const s32 *)e;
                float32x4_t den = vdupq_n_f32((float)*(const s32 *)e * (float)(s32)n), x = vrecpeq_f32(den);
                x = vmulq_f32(x, vrecpsq_f32(x, den));
                x = vmulq_f32(x, vrecpsq_f32(x, den));
                T0 = T1 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(vmulq_f32(vld1q_f32(k0), vdupq_n_f32(w0f)), x), 15), 16);
                D = hi;
            }
            for (k = 0; k < n; k += 8) {
                t = vcombine_s16(vshrn_n_s32(T0, 16), vshrn_n_s32(T1, 16));
                T0 = vaddq_s32(T0, D);
                T1 = vaddq_s32(T1, D);
                u = vcombine_s16(vshr_n_s16(vshrn_n_s32(vmlal_s16(vU0, vdu, vget_low_s16(t)), 16), 3),
                                 vshr_n_s16(vshrn_n_s32(vmlal_s16(vU0, vdu, vget_high_s16(t)), 16), 3));
                s = sm == 0 ? vminq_s16(vmaxq_s16(u, z16), wm1) : sm == 1 ? vandq_s16(u, wm1) :
                    vandq_s16(veorq_s16(u, vreinterpretq_s16_u16(vtstq_s16(u, wb))), wm1);
                vst1q_u16(sc + k, vreinterpretq_u16_s16(s));
            }
        }
        tt = v;
        if (tm == 0)
            tt = tt < 0 ? 0 : tt > (s32)th - 1 ? (s32)th - 1 : tt;
        else if (tm == 1 || !(tt & th))
            tt &= th - 1;
        else
            tt = ~tt & (th - 1);
        row = data + (u32)tt * tw * (paletted ? 1 : 4);
        last = (n - 1) & ~7u;
        if (tt != stt) {
            stt = tt;
            for (k = 0; k < n; k += 8) {
                const unsigned short *s = sc + k;
                u32 *q = sh + k;
                uint32x4_t B0, B1;
                uint8x8_t am, ao;
                if (paletted) {
                    q[0] = pal[row[s[0]]]; q[1] = pal[row[s[1]]]; q[2] = pal[row[s[2]]]; q[3] = pal[row[s[3]]];
                    q[4] = pal[row[s[4]]]; q[5] = pal[row[s[5]]]; q[6] = pal[row[s[6]]]; q[7] = pal[row[s[7]]];
                } else {
                    const u32 *t = (const u32 *)row;
                    q[0] = t[s[0]]; q[1] = t[s[1]]; q[2] = t[s[2]]; q[3] = t[s[3]];
                    q[4] = t[s[4]]; q[5] = t[s[5]]; q[6] = t[s[6]]; q[7] = t[s[7]];
                }
                if (!white && pa == 31) {        /* (the 4 bytes of each pixel together: the alpha, times 63, stays as it is) */
                    uint8x16_t a = vld1q_u8((const u8 *)q), b = vld1q_u8((const u8 *)(q + 4));
                    uint8x8_t a0 = vget_low_u8(a), a1 = vget_high_u8(a), b0 = vget_low_u8(b), b1 = vget_high_u8(b);
                    uint16x8_t x0 = vaddl_u8(a0, vc4), x1 = vaddl_u8(a1, vc4), y0 = vaddl_u8(b0, vc4), y1 = vaddl_u8(b1, vc4);
                    x0 = vmlal_u8(x0, a0, vc4); x1 = vmlal_u8(x1, a1, vc4); y0 = vmlal_u8(y0, b0, vc4); y1 = vmlal_u8(y1, b1, vc4);
                    vst1q_u8((u8 *)q, vcombine_u8(vshrn_n_u16(x0, 6), vshrn_n_u16(x1, 6)));
                    vst1q_u8((u8 *)(q + 4), vcombine_u8(vshrn_n_u16(y0, 6), vshrn_n_u16(y1, 6)));
                } else if (!white) {
                    uint8x8x4_t T = vld4_u8((const u8 *)q);
                    T.val[0] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcr, T.val[0]), vcr, T.val[0]), 6);
                    T.val[1] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcg, T.val[1]), vcg, T.val[1]), 6);
                    T.val[2] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcb, T.val[2]), vcb, T.val[2]), 6);
                    T.val[3] = vshrn_n_u16(vmlal_u8(vaddl_u8(vpa, T.val[3]), vpa, T.val[3]), 5);
                    vst4_u8((u8 *)q, T);
                }
                B0 = vld1q_u32(q);
                B1 = vld1q_u32(q + 4);
                am = vmovn_u16(vcombine_u16(vmovn_u32(vcgtq_u32(B0, vaw)), vmovn_u32(vcgtq_u32(B1, vaw))));
                ao = vand_u8(am, vmovn_u16(vcombine_u16(vmovn_u32(vcgtq_u32(B0, vow)), vmovn_u32(vcgtq_u32(B1, vow)))));
                cls[k >> 3] = !vget_lane_u64(vreinterpret_u64_u8(am), 0) ? 1 : vget_lane_u64(vreinterpret_u64_u8(ao), 0) == ~0ull ? 3 : 2;
            }
        }
        lv.dp = dp;
        lv.cp = cp;
        lv.sh = sh;
        lv.cls = cls;
        lv.mk = mk;
        lv.n = (n + 7) >> 3;
        lv.w = w;
        lv.dn = dn;
        vst1_u8(lv.tail, vld1_u8(tail + 8 - (n - last)));
        for (k = 0; k < n; k += 8) {
            uint32x4_t D0, D1, z0, z1, m0, m1, B0, B1;
            uint8x8_t am, ao;
            uint8x8x4_t T;
            u32 c;
            if (!eq) {
                u32 left = lv.n ? f3d_level_row(&lv) : 0;
                if (!left)
                    break;
                k = (((n + 7) >> 3) - left) * 8;
                lv.dp += 8;
                lv.cp += 8;
                lv.sh += 8;
                lv.cls++;
                lv.mk += 8;
                lv.n--;
            }
            c = cls[k >> 3];
            if (c == 1) {
                if (emark)
                    vst1_u8(mk + k, vz8);
                continue;
            }
#ifdef F3D_LPLD
            __builtin_prefetch(dp + k + F3D_LPLD);      /* half the time of this loop was the wait for the depth */
#endif
            D0 = vld1q_u32(dp + k); D1 = vld1q_u32(dp + k + 4); z0 = vandq_u32(D0, m24); z1 = vandq_u32(D1, m24);
            if (eq) {
                m0 = vcltq_u32(vreinterpretq_u32_s32(vabsq_s32(vreinterpretq_s32_u32(vsubq_u32(vw, z0)))), c100);
                m1 = vcltq_u32(vreinterpretq_u32_s32(vabsq_s32(vreinterpretq_s32_u32(vsubq_u32(vw, z1)))), c100);
            } else if (le) {
                m0 = vcgeq_u32(z0, vw);
                m1 = vcgeq_u32(z1, vw);
            } else {
                m0 = vcgtq_u32(z0, vw);
                m1 = vcgtq_u32(z1, vw);
            }
            B0 = vld1q_u32(sh + k);
            B1 = vld1q_u32(sh + k + 4);
            if (c == 2) {
                m0 = vandq_u32(m0, vcgtq_u32(B0, vaw));
                m1 = vandq_u32(m1, vcgtq_u32(B1, vaw));
            }
            am = vmovn_u16(vcombine_u16(vmovn_u32(m0), vmovn_u32(m1)));
            if (k == last)
                am = vand_u8(am, vld1_u8(tail + 8 - (n - k)));
            if (emark)
                vst1_u8(mk + k, am);
            if (!vget_lane_u64(vreinterpret_u64_u8(am), 0))
                continue;
            if (alpha && c == 2) {
                T = vld4_u8((const u8 *)(sh + k));
                ao = T.val[3];
                uint8x8_t opq = vceq_u8(ao, v1f), da, oa, I, m2, w8;
                uint8x8x4_t C;
                int16x8_t o16, w16;
                uint32x4_t o0, o1, w0, w1, N0 = vdn, N1 = vdn;
                C = vld4_u8((u8 *)(cp + k));
                da = vand_u8(C.val[3], v1f);
                oa = vmax_u8(ao, da);
                I = vld1_u8(ip + k);
                any8 = vorr_u8(any8, am);
                if (blend) {
                    uint8x8_t dz = vceq_u8(da, vz8), a1 = vbsl_u8(dz, v1f, ao), a2 = vbic_u8(vsub_u8(v1f, ao), dz);
                    T.val[0] = vshrn_n_u16(vmlal_u8(vmlal_u8(vmovl_u8(T.val[0]), T.val[0], a1), C.val[0], a2), 5);
                    T.val[1] = vshrn_n_u16(vmlal_u8(vmlal_u8(vmovl_u8(T.val[1]), T.val[1], a1), C.val[1], a2), 5);
                    T.val[2] = vshrn_n_u16(vmlal_u8(vmlal_u8(vmovl_u8(T.val[2]), T.val[2], a1), C.val[2], a2), 5);
                }
                m2 = vbic_u8(am, vbic_u8(vceq_u8(I, vpid8), opq));
                if (fog)
                    oa = vorr_u8(oa, vbsl_u8(opq, v80, vand_u8(C.val[3], v80)));
                C.val[0] = vbsl_u8(m2, T.val[0], C.val[0]);
                C.val[1] = vbsl_u8(m2, T.val[1], C.val[1]);
                C.val[2] = vbsl_u8(m2, T.val[2], C.val[2]);
                C.val[3] = vbsl_u8(m2, oa, C.val[3]);
                vst4_u8((u8 *)(cp + k), C);
                vst1_u8(ip + k, vbsl_u8(vbic_u8(m2, opq), vpid8, I));
                if (pa != 31 && !dbit)
                    continue;
                if (dbit) {
                    o16 = vmovl_s8(vreinterpret_s8_u8(opq));
                    o0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(o16)));
                    o1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(o16)));
                    w8 = m2;
                    N0 = vbslq_u32(o0, N0, vbslq_u32(m24, N0, D0));
                    N1 = vbslq_u32(o1, N1, vbslq_u32(m24, N1, D1));
                } else
                    w8 = vand_u8(m2, opq);
                w16 = vmovl_s8(vreinterpret_s8_u8(w8));
                w0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(w16)));
                w1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(w16)));
                vst1q_u32(dp + k, vbslq_u32(w0, N0, D0));
                vst1q_u32(dp + k + 4, vbslq_u32(w1, N1, D1));
                continue;
            }
            anyfull = 1;
            {
                uint32x4_t o0 = vorrq_u32(B0, vfw), o1 = vorrq_u32(B1, vfw);
                if (vget_lane_u64(vreinterpret_u64_u8(am), 0) == ~0ull) {
                    vst1q_u32(cp + k, o0);
                    vst1q_u32(cp + k + 4, o1);
                    vst1q_u32(dp + k, vdn);
                    vst1q_u32(dp + k + 4, vdn);
                } else {
                    int16x8_t a16 = vmovl_s8(vreinterpret_s8_u8(am));
                    m0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(a16)));
                    m1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(a16)));
                    vst1q_u32(cp + k, vbslq_u32(m0, o0, vld1q_u32(cp + k)));
                    vst1q_u32(cp + k + 4, vbslq_u32(m1, o1, vld1q_u32(cp + k + 4)));
                    vst1q_u32(dp + k, vbslq_u32(m0, vdn, D0));
                    vst1q_u32(dp + k + 4, vbslq_u32(m1, vdn, D1));
                }
            }
        }
        if (emark) {   /* edge marking: the first and the last pixels */
            u32 lo = *(const unsigned short *)(e + 1760), hh = *(const unsigned short *)(e + 1762), i, md = (dn & 0xffffff) | 0x40000000 | pid;
            if (lo > n)
                lo = n;
            for (i = 0; i < lo; i++)
                if (mk[i]) dp[i] = md;
            for (i = hh <= n ? n - hh : n; i < n; i++)
                if (mk[i]) dp[i] = md;
        }
    }
    if (en) {
        u32 k;
        for (k = 0; k < en; k++) {
            ecp[k] = ec[k];
            edp[k] = ed[k];
            if (alpha)
                eip[k] = ei[k];
        }
    }
    return anyfull || lv.any || vget_lane_u64(vreinterpret_u64_u8(any8), 0) != 0;
}
HIDDEN int f3d_level(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, u8 *ids, const u32 *wc, int zmode, int wconst, int alpha, int lo)
{
    if (!f3d_is_level(edge, height, zmode, wc != 0, wconst))
        return -1;
#define F3D_LV(a, p, w) f3d_level_(rt, edge, poly, height, color, depth, ids, wc, zmode, wconst, a, p, w)
#define F3D_LVW(w) return lo ? (alpha ? F3D_LV(1, 256, w) : F3D_LV(0, 256, w)) : (alpha ? F3D_LV(1, 512, w) : F3D_LV(0, 512, w))
    if (f3d_fulll && *(unsigned short *)(edge + 0x420) >> 3 == 63 && *(unsigned short *)(edge + 0x422) >> 3 == 63 &&
        *(unsigned short *)(edge + 0x582) >> 3 == 63 && (*(u32 *)(poly + 4) >> 16 & 31) == 31)
        F3D_LVW(1);
    F3D_LVW(0);
}
