/* Opaque polygons with a texture, by W, with the usual depth test: the same as f3d_v8.h (F3D_PERSP 5), with the work of the rows by hand
   in f3d_rows.S. Included for each length of the rows (F3D_W), with and without the map of hidden.h (F3D_HOLES).
   kind: 0 light at its full, 1 one colour (also toon), 2 several; only translucent: 3 a shadow,
   4 and 5 without texture, one colour or several. -1: not one of these (f3d_v8.h draws it) */
#ifndef F3D_FAST_COMMON
#define F3D_FAST_COMMON
struct f3d_rec;
struct f3d_rc {                          /* (the places are known to f3d_rows.S) */
    const u8 *edge;                      /* the next row */
    s32 rows;
    u32 *color, *depth;
    const unsigned short *cut;           /* hidden.h: of each row, where what can be seen begins and ends; 0: whole rows */
    u32 flags;                           /* 1 something was drawn, 2 a pixel in sight without a texel to draw */
    u32 pitch, emark;
    const float *inv;
    void (*div)(struct f3d_rec *, const u32 *, s32, s32, u32, u32, u32, u32, int);
    u32 le, pid;
    const u8 *data;
    const u32 *pal;
    u32 mode;                            /* 1 the texture stops at its sides, 2 above and below */
    short wb, hb;                        /* mirrored: its length */
    u8 pa8[8], aref8[8], pid8[8], fog8[8];
    u32 lane0, tw;
    short wm1, hm1;
    u32 fogw, idk, pa31;                 /* the ids are at idk + (colour's place) / 4; can a pixel be opaque? */
    u8 col[4];
    u32 arw, pad;
    struct f3d_rec *rec;
    u32 kfrom, ne, n;
    const u32 *dp;
    short b0[4];
} __attribute__((aligned(8)));
struct f3d_rec { short t[8]; u8 m[8], drawn[8]; u32 d[8]; } __attribute__((aligned(64)));
typedef char f3d_rc_size[sizeof(struct f3d_rc) == 160 ? 1 : -1];
typedef char f3d_rec_size[sizeof(struct f3d_rec) == 64 ? 1 : -1];
typedef void (*f3d_runfn)(struct f3d_rc *);
#define F3D_RB(n) extern void n##32(struct f3d_rc *) HIDDEN, n##p(struct f3d_rc *) HIDDEN, n##32g(struct f3d_rc *) HIDDEN, n##pg(struct f3d_rc *) HIDDEN;
F3D_RB(f3d_run_w) F3D_RB(f3d_run_c) F3D_RB(f3d_run_g) F3D_RB(f3d_run_tc) F3D_RB(f3d_run_tg)
extern void f3d_run_tcn(struct f3d_rc *) HIDDEN, f3d_run_tgn(struct f3d_rc *) HIDDEN, f3d_run_ts(struct f3d_rc *) HIDDEN, f3d_run_mark(struct f3d_rc *) HIDDEN;
/* the few rows where w changes so much (or so short) that the step is a division: f3d_v8.h's own way, n pixels from kfrom to ne */
static __attribute__((noinline)) void f3d_rowa_div(struct f3d_rec *rec, const u32 *dp, s32 w0, s32 dw, u32 n, u32 kfrom, u32 ne, u32 pid, int le)
{
    static const float k0[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    float w0f = (float)w0, dwf = (float)dw, nw = (float)(s32)(w0 + dw) * (float)(s32)n;
    float32x4_t ka = vld1q_f32(k0), kb = vld1q_f32(k0 + 4), d8 = vdupq_n_f32(8.0f * dwf), n8 = vdupq_n_f32(8.0f * w0f);
    float32x4_t den0 = vmlsq_f32(vdupq_n_f32(nw), ka, vdupq_n_f32(dwf)), den1 = vmlsq_f32(vdupq_n_f32(nw), kb, vdupq_n_f32(dwf)),
                num0 = vmulq_f32(ka, vdupq_n_f32(w0f)), num1 = vmulq_f32(kb, vdupq_n_f32(w0f));
    int32x4_t vdw = vdupq_n_s32(dw), vw0 = vdupq_n_s32(w0);
    uint32x4_t m24 = vdupq_n_u32(0xffffff), vp = vdupq_n_u32(pid);
    u32 k;
    for (k = 0; k < ne; k += 8, rec += k > kfrom) {
        if (k >= kfrom) {
            float32x4_t e0 = vrecpeq_f32(den0), e1 = vrecpeq_f32(den1);
            int32x4_t c0, c1, w_0, w_1;
            uint32x4_t z0, z1, a, b;
            e0 = vmulq_f32(e0, vrecpsq_f32(e0, den0));
            e1 = vmulq_f32(e1, vrecpsq_f32(e1, den1));
            if (k + 4 >= ne)                     /* 1 to 4 pixels left: another step */
                e0 = vmulq_f32(e0, vrecpsq_f32(e0, den0));
            c0 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(num0, e0), 15), 16);
            c1 = vshlq_n_s32(vcvtq_n_s32_f32(vmulq_f32(num1, e1), 15), 16);
            w_0 = vaddq_s32(vqdmulhq_s32(vdw, c0), vw0);
            w_1 = vaddq_s32(vqdmulhq_s32(vdw, c1), vw0);
            z0 = vandq_u32(vld1q_u32(dp + k - kfrom), m24);
            z1 = vandq_u32(vld1q_u32(dp + k - kfrom + 4), m24);
            a = le ? vcgeq_u32(z0, vreinterpretq_u32_s32(w_0)) : vcgtq_u32(z0, vreinterpretq_u32_s32(w_0));
            b = le ? vcgeq_u32(z1, vreinterpretq_u32_s32(w_1)) : vcgtq_u32(z1, vreinterpretq_u32_s32(w_1));
            vst1q_s16(rec->t, vcombine_s16(vshrn_n_s32(c0, 16), vshrn_n_s32(c1, 16)));
            vst1_u8(rec->m, vmovn_u16(vcombine_u16(vmovn_u32(a), vmovn_u32(b))));
            vst1_u8(rec->drawn, vdup_n_u8(0));
            vst1q_u32(rec->d, vorrq_u32(vreinterpretq_u32_s32(w_0), vp));
            vst1q_u32(rec->d + 4, vorrq_u32(vreinterpretq_u32_s32(w_1), vp));
        }
        den0 = vsubq_f32(den0, d8);
        den1 = vsubq_f32(den1, d8);
        num0 = vaddq_f32(num0, n8);
        num1 = vaddq_f32(num1, n8);
    }
}
/* the same for the shadows that only mark */
static void f3d_rowmark_div(struct f3d_rec *rec, const u32 *dp, s32 w0, s32 dw, u32 n, u32 kfrom, u32 ne, u32 pid, int le)
{
    u32 k;
    f3d_rowa_div(rec, dp, w0, dw, n, 0, n, pid, 0);
    for (k = 0; k < n; k++)
        if (!rec[k >> 3].m[k & 7])
            ((u32 *)dp)[k] |= 0x80000000u;
    (void)kfrom; (void)ne; (void)le;
}
#endif
static __attribute__((noinline)) int F3D_NAME(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, const int kind, const int alpha, u8 *ids)
{
#define F3D_R4(n) { n##32, n##p, n##32g, n##pg }
    static const f3d_runfn fb[5][4] = { F3D_R4(f3d_run_w), F3D_R4(f3d_run_c), F3D_R4(f3d_run_g), F3D_R4(f3d_run_tc), F3D_R4(f3d_run_tg) };
#undef F3D_R4
    struct f3d_rec rec[66];
    struct f3d_rc c;
    static const u32 none[16];
    const u8 *tc = kind >= 3 ? (const u8 *)none : *(u8 *const *)(poly + 0xc);
    u32 attr = *(const u32 *)(poly + 4), pid = ((attr >> 24) & 63) << 24, tw = *(const unsigned short *)(tc + 0x24), th = *(const unsigned short *)(tc + 0x26);
    u32 rep = *(const unsigned short *)(poly + 2) & 15, ctl = *(const u32 *)(f3d_v3dx(rt) + 0x40), aref = (u8)*(const u32 *)(f3d_v3dx(rt) + 0x44), x0, n;
    const u8 *last = edge + (height - 1) * 4;
    f3d_runfn run;
    if ((attr & 0x4000) || (tw & 7) || tw * th > 65536 || (alpha && ((attr & 0x800) || !(ctl & 8))))
        return -1;
    if (((attr >> 4) & 3) == 2) {         /* toon: the red picks the colour, out of 32 (highlight, or several colours: f3d_v8.h) */
        const u8 *tb = *(u8 *const *)(rt + 0x24004) + 0x99b8 + (*(const unsigned short *)(edge + 0x420) >> 4 & 31);
        if ((ctl & 2) || kind == 2 || kind == 5)
            return -1;
        *(u32 *)(void *)c.col = tb[0] | tb[32] << 8 | tb[64] << 16 | 63u << 24;
    } else
        *(u32 *)(void *)c.col = (*(const unsigned short *)(edge + 0x420) >> 3 & 255) | (*(const unsigned short *)(edge + 0x422) >> 3 & 255) << 8 | (*(const unsigned short *)(edge + 0x582) >> 3 & 255) << 16 | 63u << 24;
    c.edge = edge;
    c.rows = (s32)height;
    c.color = color;
    c.depth = depth;
    c.flags = 0;
    c.pitch = F3D_W * 4;
    c.inv = f3d_inv;
    c.div = f3d_rowa_div;
    c.pid = pid;
    c.data = *(u8 *const *)(tc + 0xc);
    c.pal = *(u32 *const *)(tc + 0x10);
    c.mode = (~rep) & 3;
    c.wb = rep & 4 ? (short)tw : 0;
    c.hb = rep & 8 ? (short)th : 0;
    c.wm1 = (short)(tw - 1);
    if (rep == 3) {                      /* (v with the 3 bits after its point: one shift less in each group) */
        c.tw = tw >> 3;
        c.hm1 = (short)((th - 1) << 3);
    } else {
        c.tw = tw;
        c.hm1 = (short)(th - 1);
    }
    c.fogw = attr & 0x8000 ? 0x80000000u : 0;
    c.arw = aref << 24 | 0xffffff;
    c.rec = rec;
    vst1_u8(c.aref8, vdup_n_u8((u8)aref));
    vst1_u8(c.fog8, vdup_n_u8(attr & 0x8000 ? 0x80 : 0));
    if (alpha) {
        c.emark = 0;
        c.le = 0;
        vst1_u8(c.pa8, vdup_n_u8((u8)((attr >> 16) & 31)));
        vst1_u8(c.pid8, vdup_n_u8((u8)(pid >> 24)));
        c.pa31 = ((attr >> 16) & 31) == 31;
        c.idk = (u32)ids - ((u32)color >> 2);
    } else {
        c.emark = (ctl >> 5) & 1;
        c.le = rt == f3d_le_rt[0] || rt == f3d_le_rt[1];
    }
#ifdef F3D_HOLES
    c.cut = f3d_cut(rt);
#else
    c.cut = 0;
#endif
    if (kind < 3)
        run = fb[alpha ? 2 + kind : kind][(tc[0x2e] != 0) + (rep == 3 ? 0 : 2)];
    else if (kind == 3 && !pid) {
        run = f3d_run_mark;
        c.le = 2;
        c.div = f3d_rowmark_div;
    } else
        run = kind == 3 ? f3d_run_ts : kind == 4 ? f3d_run_tcn : f3d_run_tgn;
    x0 = *(const unsigned short *)(last + 1408);
    n = *(const unsigned short *)(last + 1584);
    if (!n || x0 + ((n + 7) & ~7u) <= F3D_W)
        run(&c);
    else {                               /* (see f3d_v8.h: the row below the last one can belong to the other core) */
        u32 ec[528] __attribute__((aligned(16))), ed[528] __attribute__((aligned(16))), *cp = color + (height - 1) * F3D_W + x0, *dp = depth + (height - 1) * F3D_W + x0, k;
        u8 ei[528] __attribute__((aligned(16))), *ip = ids + (height - 1) * F3D_W + x0;
        if (--c.rows)
            run(&c);
        for (k = 0; k < n; k += 4) {
            vst1q_u32(ec + k, vld1q_u32(cp + k));
            vst1q_u32(ed + k, vld1q_u32(dp + k));
        }
        if (alpha)
            for (k = 0; k < n; k += 8)
                vst1_u8(ei + k, vld1_u8(ip + k));
        c.rows = 1;
        c.edge = last;
        c.color = ec - x0;
        c.depth = ed - x0;
        c.idk = (u32)ei - ((u32)ec >> 2);
        run(&c);
        for (k = 0; k + 4 <= n; k += 4) {
            vst1q_u32(cp + k, vld1q_u32(ec + k));
            vst1q_u32(dp + k, vld1q_u32(ed + k));
        }
        for (; k < n; k++) {
            cp[k] = ec[k];
            dp[k] = ed[k];
        }
        if (alpha)
            for (k = 0; k < n; k++)
                ip[k] = ei[k];
    }
#ifdef F3D_HOLES
    if (!(c.flags & 2))
        f3d_hole[rt == f3d_rts[1]] = 0;
#endif
    return c.flags & 1;
}
