#ifndef F3D_V8_COMMON
#define F3D_V8_COMMON
static float f3d_inv[513];   /* 1 / n */
static float f3d_nf[32];     /* n */
static u32 f3d_nu[32];
static void f3d_v8_init(void)
{
    int i;
    for (i = 1; i <= 512; i++)
        f3d_inv[i] = 1.0f / (float)i;
    for (i = 0; i < 32; i++) {
        f3d_nf[i] = (float)i;
        f3d_nu[i] = (u32)i;
    }
}
#endif
/* v8 = v5 +
   - pass 3: a group of 8 pixels that are all drawn is stored without reading the picture and the depth first (from the
     Ocarina of Time port: +3% pixels there), and a group with none drawn is skipped; translucent polygons (0x0f / 0x0b)
     do the same where the 8 pixels are opaque (the blend of an opaque pixel is the pixel itself, its id is not stored);
   - 0x0a: the colour along the row with vqdmulh on 8 pixels at once: ((c << 15) + dc * t) >> 18 ==
     (c + ((2 * dc * t) >> 16)) >> 3 exactly (t >= 0), half the instructions.
   Same picture bit for bit.
   v9 = v8 with F3D_PERSP (rows of at least that many pixels): the step along the row is t(s) = s - s (1 - s) dw / (w1 - s dw), s = k / n.
   Where w hardly changes (n |dw| <= min w: about 95% of the pixels in GTA) the divisor is taken as its middle value,
   and t is a parabola: two additions instead of a reciprocal with two Newton steps per pixel. It is at most
   0.05 n (dw / w)^2 <= 0.05 / n pixels off (1/100 of a pixel), and exact at both ends. F3D_NAME: the function's name; F3D_ST4: the full group stored with vst4 (bench only) */
/* alpha (flags 0x0f / 0x0b): as render_polygon_alpha_blend (or alpha_pass when DISP3DCNT bit 3 is off), alpha_id_test
   and alpha_combine[_depth][_fog]; ids = the polygon-id byte plane of the first row (rows of 512) */
/* pass 1a for 8 (4) pixels, from c0, c1 = (s16)t << 16: w, depth test, depth value to write */
#undef F3D_ROWS
#ifdef F3D_HALFT   /* (these 3 can also be read from 1 pixel before the row) */
#define F3D_ROWS(type, name, g) type name##_[528] __attribute__((aligned(16))), *const name = name##_ + g
#else
#define F3D_ROWS(type, name, g) type name[520] __attribute__((aligned(16)))
#endif
#undef F3D_1A_BODY
#define F3D_1A_BODY \
            int32x4_t w_0, w_1; \
            uint32x4_t db0 = vld1q_u32(dp + k), db1 = vld1q_u32(dp + k + 4), m0, m1, z0, z1; \
            vst1q_s16(ts + k, vcombine_s16(vshrn_n_s32(c0, 16), vshrn_n_s32(c1, 16))); \
            w_0 = vaddq_s32(vqdmulhq_s32(vdw4, c0), vw0); \
            w_1 = vaddq_s32(vqdmulhq_s32(vdw4, c1), vw0); \
            z0 = vandq_u32(db0, m24); \
            z1 = vandq_u32(db1, m24); \
            if (eq) { \
                m0 = vcltq_u32(vreinterpretq_u32_s32(vabsq_s32(vsubq_s32(w_0, vreinterpretq_s32_u32(z0)))), c100); \
                m1 = vcltq_u32(vreinterpretq_u32_s32(vabsq_s32(vsubq_s32(w_1, vreinterpretq_s32_u32(z1)))), c100); \
            } else { \
                m0 = vcgtq_u32(z0, vreinterpretq_u32_s32(w_0)); \
                m1 = vcgtq_u32(z1, vreinterpretq_u32_s32(w_1)); \
            } \
            rowany = vorrq_u32(rowany, vorrq_u32(m0, m1)); \
            vst1_u8(msk + k, vmovn_u16(vcombine_u16(vmovn_u32(m0), vmovn_u32(m1)))); \
            vst1q_u32(dv + k, vorrq_u32(vreinterpretq_u32_s32(w_0), pidv)); \
            vst1q_u32(dv + k + 4, vorrq_u32(vreinterpretq_u32_s32(w_1), pidv));
#undef F3D_1A_TAIL
#define F3D_1A_TAIL \
            int32x4_t w_0; \
            uint32x4_t z0 = vandq_u32(vld1q_u32(dp + k), m24), m0; \
            vst1_s16(ts + k, vshrn_n_s32(c0, 16)); \
            w_0 = vaddq_s32(vqdmulhq_s32(vdw4, c0), vw0); \
            if (eq) \
                m0 = vcltq_u32(vreinterpretq_u32_s32(vabsq_s32(vsubq_s32(w_0, vreinterpretq_s32_u32(z0)))), c100); \
            else \
                m0 = vcgtq_u32(z0, vreinterpretq_u32_s32(w_0)); \
            rowany = vorrq_u32(rowany, m0); \
            vst1_lane_u32((u32 *)(msk + k), vreinterpret_u32_u8(vmovn_u16(vcombine_u16(vmovn_u32(m0), vmovn_u32(m0)))), 0); \
            vst1q_u32(dv + k, vorrq_u32(vreinterpretq_u32_s32(w_0), pidv));
static int F3D_NAME(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, int gour, int alpha, u8 *ids
#ifdef F3D_EXT
                    , int notex, const u32 *wc   /* no texture (0x0d); one depth for the whole polygon (flags 0x30) */
#endif
                    )
{
#ifndef F3D_EXT
    enum { notex = 0 };
#endif
    u32 attr = *(u32 *)(poly + 4), pid = ((attr >> 24) & 63) << 24, pa = (attr >> 16) & 31;
    u32 fog = attr & 0x8000, eq = attr & 0x4000;
#ifdef F3D_EXT
    static const u32 none[16];
    u8 *tc = notex ? (u8 *)none : *(u8 **)(poly + 0xc);
#else
    u8 *tc = *(u8 **)(poly + 0xc);
#endif
    u32 tw = *(unsigned short *)(tc + 0x24), th = *(unsigned short *)(tc + 0x26);
    u8 *data = *(u8 **)(tc + 0xc);
    u32 *pal = *(u32 **)(tc + 0x10), paletted = tc[0x2e];
    u32 rep = *(unsigned short *)(poly + 2) & 15;
    u32 sm = (rep & 1) ? ((rep & 4) ? 2 : 1) : 0, tm = (rep & 2) ? ((rep & 8) ? 2 : 1) : 0;
    u32 emark = alpha ? 0 : *(u32 *)(f3d_v3dx(rt) + 0x40) & 32, blend = *(u32 *)(f3d_v3dx(rt) + 0x40) & 8, dbit = attr & 0x800;
    uint8x8_t any8 = vdup_n_u8(0), v1f = vdup_n_u8(31), v80 = vdup_n_u8(0x80), vpid8 = vdup_n_u8((u8)(pid >> 24)), vz8 = vdup_n_u8(0);
    u8 aref = (u8)*(u32 *)(f3d_v3dx(rt) + 0x44);
    uint32x4_t anyv = vdupq_n_u32(0), pidv = vdupq_n_u32(pid), m24 = vdupq_n_u32(0xffffff), c100 = vdupq_n_u32(0x100),
               e40 = vdupq_n_u32(0x40000000);
    uint8x8_t vcr = vdup_n_u8((u8)(*(unsigned short *)(edge + 0x420) >> 3)), vcg = vdup_n_u8((u8)(*(unsigned short *)(edge + 0x422) >> 3)),
              vcb = vdup_n_u8((u8)(*(unsigned short *)(edge + 0x582) >> 3)), vpa = vdup_n_u8((u8)pa), varef = vdup_n_u8(aref),
              vfog = vdup_n_u8(fog ? 0x80 : 0);
#ifdef F3D_EXT
    /* toon and highlight (polygon mode 2): the red of the vertex colour picks one of the 32 colours of the DS's toon
       table (3 planes of 32 bytes here). Toon: that colour instead of the vertex one (render_polygon_toon_load).
       Highlight (DISP3DCNT bit 1): the texture times the red, then that colour added, 63 at most. */
    int toon = ((attr >> 4) & 3) == 2, high = toon && (*(u32 *)(f3d_v3dx(rt) + 0x40) & 2);
    uint8x8x4_t TR = {{ vdup_n_u8(0) }}, TG = TR, TB = TR;
    uint8x8_t har = vdup_n_u8(0), hag = har, hab = har, v63 = vdup_n_u8(63);
    if (toon) {
        const u8 *tb = *(u8 **)(rt + 0x24004) + 0x99b8;
        uint8x8_t i5 = vshr_n_u8(vcr, 1);
        u32 q;
        for (q = 0; q < 4; q++) {
            TR.val[q] = vld1_u8(tb + 8 * q);
            TG.val[q] = vld1_u8(tb + 32 + 8 * q);
            TB.val[q] = vld1_u8(tb + 64 + 8 * q);
        }
        har = vtbl4_u8(TR, i5);
        hag = vtbl4_u8(TG, i5);
        hab = vtbl4_u8(TB, i5);
        if (!high) {
            vcr = har; vcg = hag; vcb = hab;
        } else if (notex) {
            vcr = vmin_u8(vadd_u8(vcr, har), v63);
            vcg = vmin_u8(vadd_u8(vcg, hag), v63);
            vcb = vmin_u8(vadd_u8(vcb, hab), v63);
        } else
            vcg = vcb = vcr;
    }
#endif
    int16x8_t wm1 = vdupq_n_s16((short)(tw - 1)), hm1 = vdupq_n_s16((short)(th - 1)), wb = vdupq_n_s16((short)tw),
              hb = vdupq_n_s16((short)th), z16 = vdupq_n_s16(0);
    uint16x4_t vtw = vdup_n_u16((unsigned short)tw);
    static const float k0[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    static const u32 lanes[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    float32x4_t ka = vld1q_f32(k0), kb = vld1q_f32(k0 + 4);
    uint32x4_t la = vld1q_u32(lanes), lb = vld1q_u32(lanes + 4), v8 = vdupq_n_u32(8);
    u32 adr[520] __attribute__((aligned(16))), tex[520] __attribute__((aligned(16)));
    F3D_ROWS(u32, dv, 4);
    F3D_ROWS(u8, msk, 8);
    F3D_ROWS(short, ts, 8);
    u8 crb[520] __attribute__((aligned(16))), cgb[520] __attribute__((aligned(16))), cbb[520] __attribute__((aligned(16)));
    u32 r, anyfull = 0;
#ifdef F3D_NARROW
    static const u32 lane4[2][4] __attribute__((aligned(16))) = { { 0, 1, 2, 3 }, { 4, 5, 6, 7 } };
    uint32x4_t l0 = vld1q_u32(lane4[0]), l1 = vld1q_u32(lane4[1]);
#endif
    for (r = 0; r < height; r++, color += 512, depth += 512, ids += 512) {
        u32 x0 = *(unsigned short *)(edge + 1408 + r * 4), n = *(unsigned short *)(edge + 1584 + r * 4);
#ifdef F3D_NARROW
        /* short rows (most of the rows of small polygons): the passes below cost 0.7 us before the first pixel. Here a
           group of 8 goes from the depth test to the picture in one go, in registers, and is left if nothing is nearer */
        if (n <= F3D_NARROW && !alpha
#ifdef F3D_EXT
            && !wc && !notex
#endif
            ) {
            const u8 *er = edge + r * 4;
            int32x2_t W2 = vld1_dup_s32((const s32 *)er), DW2 = vld1_dup_s32((const s32 *)(er + 0xb0));
            int32x4_t vw = vdupq_lane_s32(W2, 0), vd = vdupq_lane_s32(DW2, 0);
            float32x2_t wf = vcvt_f32_s32(W2), df = vcvt_f32_s32(DW2), nw2 = vmul_f32(vcvt_f32_s32(vadd_s32(W2, DW2)), vld1_dup_f32(&f3d_nf[n]));
            float32x4_t n0 = vmulq_lane_f32(ka, wf, 0), e0 = vmlsq_lane_f32(vdupq_lane_f32(nw2, 0), ka, df, 0),
                        n1 = vmulq_lane_f32(kb, wf, 0), e1 = vmlsq_lane_f32(vdupq_lane_f32(nw2, 0), kb, df, 0);
            uint32x4_t vn = vld1q_dup_u32(&f3d_nu[n]), i0 = l0, i1 = l1;
            u32 *cp = color + x0, *dp = depth + x0, g;
            for (g = 0; g < n; g += 8, cp += 8, dp += 8) {
                float32x4_t a0, a1;
                int32x4_t c0, c1, w_0, w_1;
                uint32x4_t D0, D1, z0, z1, m0, m1;
                uint32x2_t any;
                if (g) {
                    float32x2_t w8 = vmul_n_f32(wf, 8.0f), d8 = vmul_n_f32(df, 8.0f);
                    n0 = vaddq_f32(n0, vdupq_lane_f32(w8, 0));
                    n1 = vaddq_f32(n1, vdupq_lane_f32(w8, 0));
                    e0 = vsubq_f32(e0, vdupq_lane_f32(d8, 0));
                    e1 = vsubq_f32(e1, vdupq_lane_f32(d8, 0));
                    i0 = vaddq_u32(i0, vdupq_n_u32(8));
                    i1 = vaddq_u32(i1, vdupq_n_u32(8));
                }
                a0 = vrecpeq_f32(e0);
                a1 = vrecpeq_f32(e1);
                a0 = vmulq_f32(a0, vrecpsq_f32(a0, e0));
                a1 = vmulq_f32(a1, vrecpsq_f32(a1, e1));
                a0 = vmulq_f32(a0, vrecpsq_f32(a0, e0));
                a1 = vmulq_f32(a1, vrecpsq_f32(a1, e1));
                c0 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(n0, a0), 15), 16);
                c1 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(n1, a1), 15), 16);
                w_0 = vaddq_s32(vqdmulhq_s32(vd, c0), vw);
                w_1 = vaddq_s32(vqdmulhq_s32(vd, c1), vw);
                D0 = vld1q_u32(dp);
                D1 = vld1q_u32(dp + 4);
                z0 = vandq_u32(D0, m24);
                z1 = vandq_u32(D1, m24);
                if (eq) {
                    m0 = vcltq_u32(vreinterpretq_u32_s32(vabdq_s32(w_0, vreinterpretq_s32_u32(z0))), c100);
                    m1 = vcltq_u32(vreinterpretq_u32_s32(vabdq_s32(w_1, vreinterpretq_s32_u32(z1))), c100);
                } else {
                    m0 = vcgtq_u32(z0, vreinterpretq_u32_s32(w_0));
                    m1 = vcgtq_u32(z1, vreinterpretq_u32_s32(w_1));
                }
                m0 = vandq_u32(m0, vcgtq_u32(vn, i0));
                m1 = vandq_u32(m1, vcgtq_u32(vn, i1));
                any = vorr_u32(vmovn_u64(vreinterpretq_u64_u32(vorrq_u32(m0, m1))), vshrn_n_u64(vreinterpretq_u64_u32(vorrq_u32(m0, m1)), 32));
                if (!(vget_lane_u32(any, 0) | vget_lane_u32(any, 1)))
                    continue;
                {
                    u32 ad[8] __attribute__((aligned(16))), tx[8] __attribute__((aligned(16)));
                    int16x8_t t = vcombine_s16(vshrn_n_s32(c0, 16), vshrn_n_s32(c1, 16)), u, v, s, tt;
                    int16x4_t uv = vreinterpret_s16_u32(vld1_dup_u32((const u32 *)(er + 704))), duv = vreinterpret_s16_u32(vld1_dup_u32((const u32 *)(er + 880)));
                    int32x4_t UV0 = vaddq_s32(vshll_n_s16(uv, 15), vreinterpretq_s32_u32(vandq_u32(vcgtq_s32(vmovl_s16(duv), vdupq_n_s32(0)), vdupq_n_u32(0x400))));
                    int32x4_t U0 = vdupq_lane_s32(vget_low_s32(UV0), 0), V0 = vdupq_lane_s32(vget_low_s32(UV0), 1);
                    uint8x8_t R = vcr, G = vcg, B = vcb, ao, am;
                    uint8x8x4_t T;
                    uint32x4_t o0, o1, N0, N1;
                    u = vcombine_s16(vshr_n_s16(vshrn_n_s32(vmlal_lane_s16(U0, vget_low_s16(t), duv, 0), 16), 3),
                                     vshr_n_s16(vshrn_n_s32(vmlal_lane_s16(U0, vget_high_s16(t), duv, 0), 16), 3));
                    v = vcombine_s16(vshr_n_s16(vshrn_n_s32(vmlal_lane_s16(V0, vget_low_s16(t), duv, 1), 16), 3),
                                     vshr_n_s16(vshrn_n_s32(vmlal_lane_s16(V0, vget_high_s16(t), duv, 1), 16), 3));
                    if (sm == 0) s = vminq_s16(vmaxq_s16(u, z16), wm1);
                    else if (sm == 1) s = vandq_s16(u, wm1);
                    else s = vandq_s16(veorq_s16(u, vreinterpretq_s16_u16(vtstq_s16(u, wb))), wm1);
                    if (tm == 0) tt = vminq_s16(vmaxq_s16(v, z16), hm1);
                    else if (tm == 1) tt = vandq_s16(v, hm1);
                    else tt = vandq_s16(veorq_s16(v, vreinterpretq_s16_u16(vtstq_s16(v, hb))), hm1);
                    vst1q_u32(ad, vmlal_u16(vmovl_u16(vreinterpret_u16_s16(vget_low_s16(s))), vreinterpret_u16_s16(vget_low_s16(tt)), vtw));
                    vst1q_u32(ad + 4, vmlal_u16(vmovl_u16(vreinterpret_u16_s16(vget_high_s16(s))), vreinterpret_u16_s16(vget_high_s16(tt)), vtw));
                    if (gour) {
                        int16x4_t rg = vreinterpret_s16_u32(vld1_dup_u32((const u32 *)(er + 1056))), drg = vreinterpret_s16_u32(vld1_dup_u32((const u32 *)(er + 1232)));
                        R = vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(vdupq_lane_s16(rg, 0), vqdmulhq_lane_s16(t, drg, 0))), 3);
                        G = vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(vdupq_lane_s16(rg, 1), vqdmulhq_lane_s16(t, drg, 1))), 3);
                        B = vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(vld1q_dup_s16((const short *)(er + 1410)), vqdmulhq_s16(t, vld1q_dup_s16((const short *)(er + 1586))))), 3);
#ifdef F3D_EXT
                        if (toon) {
                            uint8x8_t i5 = vshr_n_u8(R, 1), x = vtbl4_u8(TR, i5), y = vtbl4_u8(TG, i5), zz = vtbl4_u8(TB, i5);
                            if (high) {
                                G = B = R;
                                har = x; hag = y; hab = zz;
                            } else {
                                R = x; G = y; B = zz;
                            }
                        }
#endif
                    }
                    if (paletted) {
                        u32 a0 = data[ad[0]], a1 = data[ad[1]], a2 = data[ad[2]], a3 = data[ad[3]];
                        tx[0] = pal[a0]; tx[1] = pal[a1]; tx[2] = pal[a2]; tx[3] = pal[a3];
                        if (n - g > 4) {
                            a0 = data[ad[4]]; a1 = data[ad[5]]; a2 = data[ad[6]]; a3 = data[ad[7]];
                            tx[4] = pal[a0]; tx[5] = pal[a1]; tx[6] = pal[a2]; tx[7] = pal[a3];
                        }
                    } else {
                        const u32 *d32 = (const u32 *)data;
                        tx[0] = d32[ad[0]]; tx[1] = d32[ad[1]]; tx[2] = d32[ad[2]]; tx[3] = d32[ad[3]];
                        if (n - g > 4) {
                            tx[4] = d32[ad[4]]; tx[5] = d32[ad[5]]; tx[6] = d32[ad[6]]; tx[7] = d32[ad[7]];
                        }
                    }
                    T = vld4_u8((u8 *)tx);
                    T.val[0] = vshrn_n_u16(vmlal_u8(vaddl_u8(R, T.val[0]), R, T.val[0]), 6);
                    T.val[1] = vshrn_n_u16(vmlal_u8(vaddl_u8(G, T.val[1]), G, T.val[1]), 6);
                    T.val[2] = vshrn_n_u16(vmlal_u8(vaddl_u8(B, T.val[2]), B, T.val[2]), 6);
#ifdef F3D_EXT
                    if (high) {
                        T.val[0] = vmin_u8(vadd_u8(T.val[0], har), v63);
                        T.val[1] = vmin_u8(vadd_u8(T.val[1], hag), v63);
                        T.val[2] = vmin_u8(vadd_u8(T.val[2], hab), v63);
                    }
#endif
                    ao = vshrn_n_u16(vmlal_u8(vaddl_u8(vpa, T.val[3]), vpa, T.val[3]), 5);
                    am = vcgt_u8(ao, varef);
                    T.val[3] = vorr_u8(ao, vfog);
                    {
                        uint8x8x2_t rg = vzip_u8(T.val[0], T.val[1]), ba = vzip_u8(T.val[2], T.val[3]);
                        uint16x4x2_t lo = vzip_u16(vreinterpret_u16_u8(rg.val[0]), vreinterpret_u16_u8(ba.val[0])),
                                     hi = vzip_u16(vreinterpret_u16_u8(rg.val[1]), vreinterpret_u16_u8(ba.val[1]));
                        int16x8_t a16 = vmovl_s8(vreinterpret_s8_u8(am));
                        o0 = vreinterpretq_u32_u16(vcombine_u16(lo.val[0], lo.val[1]));
                        o1 = vreinterpretq_u32_u16(vcombine_u16(hi.val[0], hi.val[1]));
                        m0 = vandq_u32(m0, vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(a16))));
                        m1 = vandq_u32(m1, vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(a16))));
                    }
                    N0 = vorrq_u32(vreinterpretq_u32_s32(w_0), pidv);
                    N1 = vorrq_u32(vreinterpretq_u32_s32(w_1), pidv);
                    if (emark) {   /* the first lo and the last hi pixels are marked as edge */
                        u32 lo = *(const unsigned short *)(er + 1760), hi = *(const unsigned short *)(er + 1762);
                        uint32x4_t vl = vdupq_n_u32(lo), vh = vdupq_n_u32(hi <= n ? n - hi : n);
                        N0 = vorrq_u32(N0, vandq_u32(vorrq_u32(vcgtq_u32(vl, i0), vcgeq_u32(i0, vh)), e40));
                        N1 = vorrq_u32(N1, vandq_u32(vorrq_u32(vcgtq_u32(vl, i1), vcgeq_u32(i1, vh)), e40));
                    }
                    anyv = vorrq_u32(anyv, vorrq_u32(m0, m1));
                    vst1q_u32(cp, vbslq_u32(m0, o0, vld1q_u32(cp)));
                    vst1q_u32(dp, vbslq_u32(m0, N0, D0));
                    if (n - g > 4) {
                        vst1q_u32(cp + 4, vbslq_u32(m1, o1, vld1q_u32(cp + 4)));
                        vst1q_u32(dp + 4, vbslq_u32(m1, N1, D1));
                    }
                }
            }
            continue;
        }
#endif
        s32 w0 = *(s32 *)(edge + r * 4), dw = *(s32 *)(edge + 0xb0 + r * 4);
#ifdef F3D_EXT
        if (wc) {
            w0 = (s32)*wc;
            dw = 0;
        }
#endif
        float w0f = (float)w0, dwf = (float)dw, nw = (float)(s32)(w0 + dw) * (float)(s32)n;
        float32x4_t den0, den1, num0, num1, d8 = vdupq_n_f32(8.0f * dwf), n8 = vdupq_n_f32(8.0f * w0f);
        int32x4_t vdw4 = vdupq_n_s32(dw);
        int32x4_t vw0 = vdupq_n_s32(w0);
        uint32x4_t rowany = vdupq_n_u32(0);
        u32 *cp = color + x0, *dp = depth + x0, k;
        if (!n)
            continue;
#ifdef F3D_EXT
        if (wc) {   /* t in equal steps (render_polygon_setup_perspective_steps_w_constant) */
            static const s32 kk[4] = { 0, 1, 2, 3 };
            s32 st = ((const s32 *)0x0aee0520)[n];
            int32x4_t T0 = vmulq_n_s32(vld1q_s32(kk), st), T1 = vaddq_s32(T0, vdupq_n_s32(4 * st)), D = vdupq_n_s32(8 * st),
                      hi16 = vdupq_n_s32((s32)0xffff0000);
            for (k = 0; k + 4 < n; k += 8) {
                int32x4_t c0 = vandq_s32(T0, hi16), c1 = vandq_s32(T1, hi16);
                T0 = vaddq_s32(T0, D);
                T1 = vaddq_s32(T1, D);
                F3D_1A_BODY
            }
            if (k < n) {
                int32x4_t c0 = vandq_s32(T0, hi16);
                F3D_1A_TAIL
            }
            goto done_1a;
        }
#endif
#ifdef F3D_PERSP
        {
        u32 wl = (u32)(dw < 0 ? w0 + dw : w0), ad = (u32)(dw < 0 ? -dw : dw);
        if (n >= F3D_PERSP && (u64)ad * n <= wl) {
            static const s32 kk[4] = { 0, 1, 2, 3 }, kk2[4] = { 0, 1, 4, 9 };
            float in = f3d_inv[n], C = dwf / (w0f + 0.5f * dwf);
            float32x2_t ab = vset_lane_f32(C * in * in, vdup_n_f32((1.0f - C) * in), 1);
            int32x2_t AB = vcvt_n_s32_f32(ab, 30);   /* t(k) = A k + B k^2, in 1 / 2^30 */
            int32x4_t K = vld1q_s32(kk), K2 = vld1q_s32(kk2), DD = vshlq_n_s32(vdupq_lane_s32(AB, 1), 7);
            int32x4_t T0 = vmlaq_lane_s32(vmulq_lane_s32(K, AB, 0), K2, AB, 1);
            int32x4_t s4 = vaddq_s32(vshlq_n_s32(vdupq_lane_s32(AB, 0), 2), vshlq_n_s32(vdupq_lane_s32(AB, 1), 4)),
                      e4 = vshlq_n_s32(vmulq_lane_s32(K, AB, 1), 3);   /* t(k + 4) - t(k) = 4A + 16B + 8Bk */
            int32x4_t T1 = vaddq_s32(T0, vaddq_s32(s4, e4));
            int32x4_t D0 = vaddq_s32(vaddq_s32(vshlq_n_s32(s4, 1), vshlq_n_s32(vdupq_lane_s32(AB, 1), 5)), vshlq_n_s32(e4, 1)),
                      D1 = vaddq_s32(D0, vshrq_n_s32(DD, 1));   /* t(k + 8) - t(k) = 8A + 64B + 16Bk */
            int32x4_t hi16 = vdupq_n_s32((s32)0xffff0000);
            for (k = 0; k + 4 < n; k += 8) {
                int32x4_t c0 = vandq_s32(vshlq_n_s32(T0, 1), hi16), c1 = vandq_s32(vshlq_n_s32(T1, 1), hi16);
                T0 = vaddq_s32(T0, D0); T1 = vaddq_s32(T1, D1);
                D0 = vaddq_s32(D0, DD); D1 = vaddq_s32(D1, DD);
                F3D_1A_BODY
            }
            if (k < n) {
                int32x4_t c0 = vandq_s32(vshlq_n_s32(T0, 1), hi16);
                F3D_1A_TAIL
            }
            goto done_1a;
        }
        }
#endif
        den0 = vmlsq_f32(vdupq_n_f32(nw), ka, vdupq_n_f32(dwf));
        den1 = vmlsq_f32(vdupq_n_f32(nw), kb, vdupq_n_f32(dwf));
        num0 = vmulq_f32(ka, vdupq_n_f32(w0f));
        num1 = vmulq_f32(kb, vdupq_n_f32(w0f));
        /* pass 1a: perspective step t, w, depth test, depth value to write */
        for (k = 0; k + 4 < n; k += 8) {
            float32x4_t e0 = vrecpeq_f32(den0), e1 = vrecpeq_f32(den1);
            int32x4_t c0, c1;
            e0 = vmulq_f32(e0, vrecpsq_f32(e0, den0));
            e1 = vmulq_f32(e1, vrecpsq_f32(e1, den1));
            e0 = vmulq_f32(e0, vrecpsq_f32(e0, den0));
            e1 = vmulq_f32(e1, vrecpsq_f32(e1, den1));
            c0 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(num0, e0), 15), 16);   /* (s16)t << 16 */
            c1 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(num1, e1), 15), 16);
            den0 = vsubq_f32(den0, d8);
            den1 = vsubq_f32(den1, d8);
            num0 = vaddq_f32(num0, n8);
            num1 = vaddq_f32(num1, n8);
            F3D_1A_BODY
        }
        if (k < n) {   /* 1 to 4 pixels left: half a group */
            float32x4_t e0 = vrecpeq_f32(den0);
            int32x4_t c0;
            e0 = vmulq_f32(e0, vrecpsq_f32(e0, den0));
            e0 = vmulq_f32(e0, vrecpsq_f32(e0, den0));
            c0 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(num0, e0), 15), 16);
            F3D_1A_TAIL
        }
#if defined(F3D_PERSP) || defined(F3D_EXT)
done_1a:
#endif
        /* pixels past the end of the row: never drawn */
        vst1_u8(msk + n, vdup_n_u8(0));
#ifdef F3D_EXT
        /* shadows (polygon mode 3): polygons with id 0 only mark, in bit 31 of the depth, the pixels where they fail the
           depth test; the ones with another id are drawn where that mark is, except on their own id
           (render_polygon_stencil_test). The rows' marks are cleared in f3d_flush. */
        if (((attr >> 4) & 3) == 3) {
            uint32x4_t top = vdupq_n_u32(0x80000000u), idm = vdupq_n_u32(0x3f000000u);
            if (!pid) {
                vst1_u8(msk + n, vdup_n_u8(0xff));
                for (k = 0; k < n; k += 8) {
                    uint8x8_t f = vmvn_u8(vld1_u8(msk + k));
                    int16x8_t w;
                    if (!vget_lane_u64(vreinterpret_u64_u8(f), 0))
                        continue;
                    w = vmovl_s8(vreinterpret_s8_u8(f));
                    vst1q_u32(dp + k, vorrq_u32(vld1q_u32(dp + k), vandq_u32(vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(w))), top)));
                    vst1q_u32(dp + k + 4, vorrq_u32(vld1q_u32(dp + k + 4), vandq_u32(vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(w))), top)));
                }
                continue;
            }
            rowany = vdupq_n_u32(0);
            for (k = 0; k < n; k += 8) {
                uint32x4_t D0 = vld1q_u32(dp + k), D1 = vld1q_u32(dp + k + 4);
                uint32x4_t q0 = vbicq_u32(vtstq_u32(D0, top), vceqq_u32(vandq_u32(D0, idm), pidv)),
                           q1 = vbicq_u32(vtstq_u32(D1, top), vceqq_u32(vandq_u32(D1, idm), pidv));
                uint8x8_t g = vand_u8(vld1_u8(msk + k), vmovn_u16(vcombine_u16(vmovn_u32(q0), vmovn_u32(q1))));
                rowany = vorrq_u32(rowany, vreinterpretq_u32_u8(vcombine_u8(g, g)));
                vst1_u8(msk + k, g);
            }
        }
#endif
        /* edge marking: the first lo and the last hi pixels get 0x40 as the top byte */
        if (emark) {
            u32 lo = *(unsigned short *)(edge + 1760 + r * 4), hi = *(unsigned short *)(edge + 1762 + r * 4), i;
            if (lo > n)
                lo = n;
            /* dv = w | pid, pid only in bits 24-29: dv & 0xffffff == w & 0xffffff */
#pragma clang loop vectorize(disable)
            for (i = 0; i < lo; i++)
                dv[i] = (dv[i] & 0xffffff) | 0x40000000 | pid;
#pragma clang loop vectorize(disable)
            for (i = (hi <= n ? n - hi : n); i < n; i++)
                dv[i] = (dv[i] & 0xffffff) | 0x40000000 | pid;
        }
#ifdef F3D_PXCOUNT   /* TEST: pixels asked for, pixels nearer than what was there (opaque, translucent) */
        {
            u32 q, ps = 0;
            for (q = 0; q < n; q++)
                ps += msk[q] != 0;
            __sync_fetch_and_add(&f3d_cnt[0], n);
            __sync_fetch_and_add(&f3d_cnt[alpha ? 2 : 1], ps);
        }
#endif
        {
            uint32x2_t mm = vorr_u32(vget_low_u32(rowany), vget_high_u32(rowany));
            if (!(vget_lane_u32(mm, 0) | vget_lane_u32(mm, 1)))
                continue;
        }
        if (f3d_skip & 8) continue;
        /* the row has visible pixels: what passes 1b and 3 need */
        u32 uv0 = *(u32 *)(edge + 704 + r * 4), duv = *(u32 *)(edge + 880 + r * 4);
        s32 du = (short)duv, dvv = (short)(duv >> 16);
        s32 U0 = ((s32)(short)uv0 << 15) + (du > 0 ? 0x400 : 0), V0 = ((s32)(short)(uv0 >> 16) << 15) + (dvv > 0 ? 0x400 : 0);
        int32x4_t vU0 = vdupq_n_s32(U0), vV0 = vdupq_n_s32(V0);
        int16x4_t vdu = vdup_n_s16((short)du), vdv = vdup_n_s16((short)dvv);
        int16x8_t vR0, vG0, vB0, vdR, vdG, vdB;
        if (gour) {   /* 0x0a: color(t) = ((c << 15) + dc * t) >> 18, as render_polygon_setup/interpolate_rgb */
            u32 rg0 = *(u32 *)(edge + 1056 + r * 4), drg = *(u32 *)(edge + 1232 + r * 4);
            u32 bb = *(u32 *)(edge + 1408 + r * 4) >> 16, dbb = *(u32 *)(edge + 1584 + r * 4) >> 16;
            vR0 = vdupq_n_s16((short)rg0);
            vG0 = vdupq_n_s16((short)(rg0 >> 16));
            vB0 = vdupq_n_s16((short)bb);
            vdR = vdupq_n_s16((short)drg);
            vdG = vdupq_n_s16((short)(drg >> 16));
            vdB = vdupq_n_s16((short)dbb);
        }
#ifdef F3D_HALFT   /* the texture is stretched 2x or more along the row: texel and colour every 2 pixels
                      (even screen columns, so that the texels keep straight sides), depth of all */
        if (!alpha && !gour && n >= F3D_HALFT && (u32)(du < 0 ? -du : du) <= 8 * n && (u32)(dvv < 0 ? -dvv : dvv) <= 8 * n) {
            u32 o = x0 & 1, m = n + o, h = (m + 1) >> 1;
            const short *t2 = ts - o;
            const u8 *mk = msk - o;
            const u32 *dn = dv - o;
            u32 *c2 = cp - o, *d2 = dp - o;
            if (o) {
                ts[-1] = ts[0];
                msk[-1] = 0;
            }
            for (k = 0; k < h; k += 8) {
                int16x8_t t = vld2q_s16(t2 + 2 * k).val[0], u, v, s, tt;
                u = vcombine_s16(vshr_n_s16(vshrn_n_s32(vmlal_s16(vU0, vdu, vget_low_s16(t)), 16), 3),
                                 vshr_n_s16(vshrn_n_s32(vmlal_s16(vU0, vdu, vget_high_s16(t)), 16), 3));
                v = vcombine_s16(vshr_n_s16(vshrn_n_s32(vmlal_s16(vV0, vdv, vget_low_s16(t)), 16), 3),
                                 vshr_n_s16(vshrn_n_s32(vmlal_s16(vV0, vdv, vget_high_s16(t)), 16), 3));
                if (sm == 0) s = vminq_s16(vmaxq_s16(u, z16), wm1);
                else if (sm == 1) s = vandq_s16(u, wm1);
                else s = vandq_s16(veorq_s16(u, vreinterpretq_s16_u16(vtstq_s16(u, wb))), wm1);
                if (tm == 0) tt = vminq_s16(vmaxq_s16(v, z16), hm1);
                else if (tm == 1) tt = vandq_s16(v, hm1);
                else tt = vandq_s16(veorq_s16(v, vreinterpretq_s16_u16(vtstq_s16(v, hb))), hm1);
                vst1q_u32(adr + k, vmlal_u16(vmovl_u16(vreinterpret_u16_s16(vget_low_s16(s))), vreinterpret_u16_s16(vget_low_s16(tt)), vtw));
                vst1q_u32(adr + k + 4, vmlal_u16(vmovl_u16(vreinterpret_u16_s16(vget_high_s16(s))), vreinterpret_u16_s16(vget_high_s16(tt)), vtw));
            }
            if (paletted)
                for (k = 0; k < h; k += 4) {
                    u32 a0 = adr[k], a1 = adr[k + 1], a2 = adr[k + 2], a3 = adr[k + 3];
                    u32 i0 = data[a0], i1 = data[a1], i2 = data[a2], i3 = data[a3];
                    tex[k] = pal[i0]; tex[k + 1] = pal[i1]; tex[k + 2] = pal[i2]; tex[k + 3] = pal[i3];
                }
            else {
                u32 *d32 = (u32 *)data;
                for (k = 0; k < h; k += 4) {
                    u32 a0 = adr[k], a1 = adr[k + 1], a2 = adr[k + 2], a3 = adr[k + 3];
                    tex[k] = d32[a0]; tex[k + 1] = d32[a1]; tex[k + 2] = d32[a2]; tex[k + 3] = d32[a3];
                }
            }
            for (k = 0; k < m; k += 16) {
                uint8x8x4_t T = vld4_u8((u8 *)(tex + k / 2));
                uint8x8_t ao, g;
                uint8x8x2_t g2;
                uint32x4x2_t e0, e1;
                u32 q;
                T.val[0] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcr, T.val[0]), vcr, T.val[0]), 6);
                T.val[1] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcg, T.val[1]), vcg, T.val[1]), 6);
                T.val[2] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcb, T.val[2]), vcb, T.val[2]), 6);
#ifdef F3D_EXT
                if (high) {
                    T.val[0] = vmin_u8(vadd_u8(T.val[0], har), v63);
                    T.val[1] = vmin_u8(vadd_u8(T.val[1], hag), v63);
                    T.val[2] = vmin_u8(vadd_u8(T.val[2], hab), v63);
                }
#endif
                ao = vshrn_n_u16(vmlal_u8(vaddl_u8(vpa, T.val[3]), vpa, T.val[3]), 5);
                g = vcgt_u8(ao, varef);
                T.val[3] = vorr_u8(ao, vfog);
                {
                    uint8x8x2_t rg = vzip_u8(T.val[0], T.val[1]), ba = vzip_u8(T.val[2], T.val[3]);
                    uint16x4x2_t lo = vzip_u16(vreinterpret_u16_u8(rg.val[0]), vreinterpret_u16_u8(ba.val[0])),
                                 hi = vzip_u16(vreinterpret_u16_u8(rg.val[1]), vreinterpret_u16_u8(ba.val[1]));
                    uint32x4_t p = vreinterpretq_u32_u16(vcombine_u16(lo.val[0], lo.val[1])), r2 = vreinterpretq_u32_u16(vcombine_u16(hi.val[0], hi.val[1]));
                    e0 = vzipq_u32(p, p);
                    e1 = vzipq_u32(r2, r2);
                }
                g2 = vzip_u8(g, g);
                for (q = 0; q < 2 && k + 8 * q < m; q++) {
                    u32 kk = k + 8 * q;
                    uint8x8_t am = vand_u8(q ? g2.val[1] : g2.val[0], vld1_u8(mk + kk));
                    uint32x4_t o0 = q ? e1.val[0] : e0.val[0], o1 = q ? e1.val[1] : e0.val[1], m0, m1;
                    u64 all = vget_lane_u64(vreinterpret_u64_u8(am), 0);
                    if (!all)
                        continue;
                    if (all == ~0ull) {
                        vst1q_u32(c2 + kk, o0);
                        vst1q_u32(c2 + kk + 4, o1);
                        vst1q_u32(d2 + kk, vld1q_u32(dn + kk));
                        vst1q_u32(d2 + kk + 4, vld1q_u32(dn + kk + 4));
                        anyfull = 1;
                        continue;
                    }
                    {
                        int16x8_t w = vmovl_s8(vreinterpret_s8_u8(am));
                        m0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(w)));
                        m1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(w)));
                    }
                    anyv = vorrq_u32(anyv, vorrq_u32(m0, m1));
                    vst1q_u32(c2 + kk, vbslq_u32(m0, o0, vld1q_u32(c2 + kk)));
                    vst1q_u32(c2 + kk + 4, vbslq_u32(m1, o1, vld1q_u32(c2 + kk + 4)));
                    vst1q_u32(d2 + kk, vbslq_u32(m0, vld1q_u32(dn + kk), vld1q_u32(d2 + kk)));
                    vst1q_u32(d2 + kk + 4, vbslq_u32(m1, vld1q_u32(dn + kk + 4), vld1q_u32(d2 + kk + 4)));
                }
            }
            continue;
        }
#endif
        /* pass 1b: texture coordinates and texel addresses (0 where the pixel is hidden) */
        if (!(f3d_skip & 1) && !notex) for (k = 0; k < n; k += 8) {
            int16x8_t t = vld1q_s16(ts + k), u, v, s, tt;
            if (gour) {
                vst1_u8(crb + k, vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(vR0, vqdmulhq_s16(vdR, t))), 3));
                vst1_u8(cgb + k, vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(vG0, vqdmulhq_s16(vdG, t))), 3));
                vst1_u8(cbb + k, vshrn_n_u16(vreinterpretq_u16_s16(vaddq_s16(vB0, vqdmulhq_s16(vdB, t))), 3));
#ifdef F3D_EXT
                if (toon) {
                    uint8x8_t rr = vld1_u8(crb + k), i5 = vshr_n_u8(rr, 1);
                    if (high) {
                        vst1_u8(cgb + k, rr);
                        vst1_u8(cbb + k, rr);
                    } else {
                        vst1_u8(crb + k, vtbl4_u8(TR, i5));
                        vst1_u8(cgb + k, vtbl4_u8(TG, i5));
                        vst1_u8(cbb + k, vtbl4_u8(TB, i5));
                    }
                }
#endif
            }
            uint8x8_t mb = vld1_u8(msk + k);
            int16x8_t m16 = vmovl_s8(vreinterpret_s8_u8(mb));
            uint32x4_t m0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(m16))), m1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(m16)));
            u = vcombine_s16(vshr_n_s16(vshrn_n_s32(vmlal_s16(vU0, vdu, vget_low_s16(t)), 16), 3),
                             vshr_n_s16(vshrn_n_s32(vmlal_s16(vU0, vdu, vget_high_s16(t)), 16), 3));
            v = vcombine_s16(vshr_n_s16(vshrn_n_s32(vmlal_s16(vV0, vdv, vget_low_s16(t)), 16), 3),
                             vshr_n_s16(vshrn_n_s32(vmlal_s16(vV0, vdv, vget_high_s16(t)), 16), 3));
            if (sm == 0)
                s = vminq_s16(vmaxq_s16(u, z16), wm1);
            else if (sm == 1)
                s = vandq_s16(u, wm1);
            else
                s = vandq_s16(veorq_s16(u, vreinterpretq_s16_u16(vtstq_s16(u, wb))), wm1);
            if (tm == 0)
                tt = vminq_s16(vmaxq_s16(v, z16), hm1);
            else if (tm == 1)
                tt = vandq_s16(v, hm1);
            else
                tt = vandq_s16(veorq_s16(v, vreinterpretq_s16_u16(vtstq_s16(v, hb))), hm1);
            vst1q_u32(adr + k, vandq_u32(m0, vmlal_u16(vmovl_u16(vreinterpret_u16_s16(vget_low_s16(s))),
                                                        vreinterpret_u16_s16(vget_low_s16(tt)), vtw)));
            vst1q_u32(adr + k + 4, vandq_u32(m1, vmlal_u16(vmovl_u16(vreinterpret_u16_s16(vget_high_s16(s))),
                                                            vreinterpret_u16_s16(vget_high_s16(tt)), vtw)));
        }
        /* pass 2 */
        if ((f3d_skip & 2) || notex) ;
        else if (paletted) {
            for (k = 0; k < n; k += 4) {
                u32 a0 = adr[k], a1 = adr[k + 1], a2 = adr[k + 2], a3 = adr[k + 3];
                u32 i0 = data[a0], i1 = data[a1], i2 = data[a2], i3 = data[a3];
                tex[k] = pal[i0]; tex[k + 1] = pal[i1]; tex[k + 2] = pal[i2]; tex[k + 3] = pal[i3];
            }
        } else {
            u32 *d32 = (u32 *)data;
            for (k = 0; k < n; k += 4) {
                u32 a0 = adr[k], a1 = adr[k + 1], a2 = adr[k + 2], a3 = adr[k + 3];
                tex[k] = d32[a0]; tex[k + 1] = d32[a1]; tex[k + 2] = d32[a2]; tex[k + 3] = d32[a3];
            }
        }
        /* pass 3 */
        if (!(f3d_skip & 4)) for (k = 0; k < n; k += 8) {
            uint8x8x4_t T;
            uint8x8_t ao, am;
            uint16x8_t am16;
            uint32x4_t m0, m1, o0, o1;
            uint8x8x2_t z;
            if (gour) {
                vcr = vld1_u8(crb + k);
                vcg = vld1_u8(cgb + k);
                vcb = vld1_u8(cbb + k);
#ifdef F3D_EXT
                if (high) {
                    uint8x8_t i5 = vshr_n_u8(vcr, 1);
                    har = vtbl4_u8(TR, i5);
                    hag = vtbl4_u8(TG, i5);
                    hab = vtbl4_u8(TB, i5);
                }
#endif
            }
#ifdef F3D_EXT
            if (notex) {
                T.val[0] = vcr;
                T.val[1] = vcg;
                T.val[2] = vcb;
                ao = vpa;
                goto shaded;
            }
#endif
            T = vld4_u8((u8 *)(tex + k));
            T.val[0] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcr, T.val[0]), vcr, T.val[0]), 6);
            T.val[1] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcg, T.val[1]), vcg, T.val[1]), 6);
            T.val[2] = vshrn_n_u16(vmlal_u8(vaddl_u8(vcb, T.val[2]), vcb, T.val[2]), 6);
#ifdef F3D_EXT
            if (high) {
                T.val[0] = vmin_u8(vadd_u8(T.val[0], har), v63);
                T.val[1] = vmin_u8(vadd_u8(T.val[1], hag), v63);
                T.val[2] = vmin_u8(vadd_u8(T.val[2], hab), v63);
            }
#endif
            ao = vshrn_n_u16(vmlal_u8(vaddl_u8(vpa, T.val[3]), vpa, T.val[3]), 5);
#ifdef F3D_EXT
shaded:
#endif
            am = vand_u8(vcgt_u8(ao, varef), vld1_u8(msk + k));
#ifdef F3D_PXCOUNT   /* TEST: nearer, but the texel is transparent */
            {
                uint64x1_t z = vpaddl_u32(vpaddl_u16(vpaddl_u8(vand_u8(vbic_u8(vld1_u8(msk + k), vcgt_u8(ao, varef)), vdup_n_u8(1)))));
                __sync_fetch_and_add(&f3d_cnt[3], (u32)vget_lane_u64(z, 0));
            }
#endif
            if (alpha) {
                if (!vget_lane_u64(vreinterpret_u64_u8(am), 0))   /* none of the 8 drawn */
                    continue;
                if (pa == 31) {   /* (only then can a pixel be opaque) */
                    u64 all = vget_lane_u64(vreinterpret_u64_u8(vand_u8(am, vceq_u8(ao, v1f))), 0);
                    if (all == ~0ull) {
                        T.val[3] = vorr_u8(ao, vfog);
                        vst4_u8((u8 *)(cp + k), T);
                        vst1q_u32(dp + k, vld1q_u32(dv + k));
                        vst1q_u32(dp + k + 4, vld1q_u32(dv + k + 4));
                        anyfull = 1;
                        continue;
                    }
                }
                uint8x8x4_t C = vld4_u8((u8 *)(cp + k));
                uint8x8_t da = vand_u8(C.val[3], v1f), oa = vmax_u8(ao, da), I = vld1_u8(ids + x0 + k), opq = vceq_u8(ao, v1f), m2, w8;
                int16x8_t m16a, o16a, w16a;
                uint32x4_t D0, D1, N0, N1, o0, o1, w0, w1;
                any8 = vorr_u8(any8, am);
                if (blend) {
                    uint8x8_t dz = vceq_u8(da, vz8), a1 = vbsl_u8(dz, v1f, ao), a2 = vbic_u8(vsub_u8(v1f, ao), dz);
                    T.val[0] = vshrn_n_u16(vmlal_u8(vmlal_u8(vmovl_u8(T.val[0]), T.val[0], a1), C.val[0], a2), 5);
                    T.val[1] = vshrn_n_u16(vmlal_u8(vmlal_u8(vmovl_u8(T.val[1]), T.val[1], a1), C.val[1], a2), 5);
                    T.val[2] = vshrn_n_u16(vmlal_u8(vmlal_u8(vmovl_u8(T.val[2]), T.val[2], a1), C.val[2], a2), 5);
                }
                m2 = vbic_u8(am, vbic_u8(vceq_u8(I, vpid8), opq));   /* same translucent id already here: not drawn */
                if (fog)
                    oa = vorr_u8(oa, vbsl_u8(opq, v80, vand_u8(C.val[3], v80)));
                C.val[0] = vbsl_u8(m2, T.val[0], C.val[0]);
                C.val[1] = vbsl_u8(m2, T.val[1], C.val[1]);
                C.val[2] = vbsl_u8(m2, T.val[2], C.val[2]);
                C.val[3] = vbsl_u8(m2, oa, C.val[3]);
                vst4_u8((u8 *)(cp + k), C);
                vst1_u8(ids + x0 + k, vbsl_u8(vbic_u8(m2, opq), vpid8, I));
                if (pa != 31 && !dbit)   /* no pixel can be opaque: the depth does not change */
                    continue;
                D0 = vld1q_u32(dp + k);
                D1 = vld1q_u32(dp + k + 4);
                N0 = vld1q_u32(dv + k);
                N1 = vld1q_u32(dv + k + 4);
                o16a = vmovl_s8(vreinterpret_s8_u8(opq));
                o0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(o16a)));
                o1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(o16a)));
                if (dbit) {   /* depth of every drawn pixel; the top byte (polygon id, flags) only where opaque */
                    w8 = m2;
                    N0 = vbslq_u32(o0, N0, vbslq_u32(m24, N0, D0));
                    N1 = vbslq_u32(o1, N1, vbslq_u32(m24, N1, D1));
                } else
                    w8 = vand_u8(m2, opq);
                (void)m16a;
                w16a = vmovl_s8(vreinterpret_s8_u8(w8));
                w0 = vreinterpretq_u32_s32(vmovl_s16(vget_low_s16(w16a)));
                w1 = vreinterpretq_u32_s32(vmovl_s16(vget_high_s16(w16a)));
                vst1q_u32(dp + k, vbslq_u32(w0, N0, D0));
                vst1q_u32(dp + k + 4, vbslq_u32(w1, N1, D1));
                continue;
            }
            u64 all = vget_lane_u64(vreinterpret_u64_u8(am), 0);
            if (!all)
                continue;
            T.val[3] = vorr_u8(ao, vfog);
#ifdef F3D_ST4
            if (all == ~0ull) {
                vst4_u8((u8 *)(cp + k), T);
                vst1q_u32(dp + k, vld1q_u32(dv + k));
                vst1q_u32(dp + k + 4, vld1q_u32(dv + k + 4));
                anyfull = 1;
                continue;
            }
#endif
            /* interleave the 4 byte planes back into 8 pixels (as vst4 would) */
            {
                uint8x8x2_t rg = vzip_u8(T.val[0], T.val[1]), ba = vzip_u8(T.val[2], T.val[3]);
                uint16x4x2_t lo = vzip_u16(vreinterpret_u16_u8(rg.val[0]), vreinterpret_u16_u8(ba.val[0])),
                             hi = vzip_u16(vreinterpret_u16_u8(rg.val[1]), vreinterpret_u16_u8(ba.val[1]));
                o0 = vreinterpretq_u32_u16(vcombine_u16(lo.val[0], lo.val[1]));
                o1 = vreinterpretq_u32_u16(vcombine_u16(hi.val[0], hi.val[1]));
            }
            (void)z;
            if (all == ~0ull) {
                vst1q_u32(cp + k, o0);
                vst1q_u32(cp + k + 4, o1);
                vst1q_u32(dp + k, vld1q_u32(dv + k));
                vst1q_u32(dp + k + 4, vld1q_u32(dv + k + 4));
                anyfull = 1;
                continue;
            }
            am16 = vreinterpretq_u16_s16(vmovl_s8(vreinterpret_s8_u8(am)));
            m0 = vreinterpretq_u32_s32(vmovl_s16(vreinterpret_s16_u16(vget_low_u16(am16))));
            m1 = vreinterpretq_u32_s32(vmovl_s16(vreinterpret_s16_u16(vget_high_u16(am16))));
            anyv = vorrq_u32(anyv, vorrq_u32(m0, m1));
            vst1q_u32(cp + k, vbslq_u32(m0, o0, vld1q_u32(cp + k)));
            vst1q_u32(cp + k + 4, vbslq_u32(m1, o1, vld1q_u32(cp + k + 4)));
            vst1q_u32(dp + k, vbslq_u32(m0, vld1q_u32(dv + k), vld1q_u32(dp + k)));
            vst1q_u32(dp + k + 4, vbslq_u32(m1, vld1q_u32(dv + k + 4), vld1q_u32(dp + k + 4)));
        }
    }
    anyv = vorrq_u32(anyv, vreinterpretq_u32_u8(vcombine_u8(any8, any8)));
    return anyfull || (vgetq_lane_u32(anyv, 0) | vgetq_lane_u32(anyv, 1) | vgetq_lane_u32(anyv, 2) | vgetq_lane_u32(anyv, 3)) != 0;
}

