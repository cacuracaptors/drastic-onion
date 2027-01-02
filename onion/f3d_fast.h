/* Opaque polygons with a texture, by W, with the usual depth test: the same as f3d_v8.h (F3D_PERSP 5), with the work of the rows by hand
   in f3d_rows.S. Included for each length of the rows (F3D_W), with and without the map of hidden.h (F3D_HOLES).
   kind: 0 light at its full, 1 one colour, 2 several. -1: not one of these (f3d_v8.h draws it) */
#ifndef F3D_FAST_COMMON
#define F3D_FAST_COMMON
struct f3d_rc {                          /* (the places are known to f3d_rows.S) */
    s32 U0, V0;
    short lane[8];                       /* du dv tw - dR dG dB - */
    short wm1, hm1;
    union { short c0[4]; u8 c[8]; } col;
    u8 fog, aref, pad0[2];
    u32 fogw, arw;
    const u8 *data;
    const u32 *pal;
    u32 mode;                            /* 1 the texture stops at its sides, 2 above and below */
    short wb, hb;                        /* mirrored: its length */
    u8 pa8[8], aref8[8], pid8[8], fog8[8];   /* the translucent ones */
    short b0[4];
    u32 pad1[2], idk, pa31;              /* the ids are at idk + (colour's place) / 4 */
} __attribute__((aligned(8)));
struct f3d_rec { short t[8]; u8 m[8], drawn[8]; u32 d[8]; } __attribute__((aligned(64)));
typedef char f3d_rc_size[sizeof(struct f3d_rc) == 120 ? 1 : -1];
typedef char f3d_rec_size[sizeof(struct f3d_rec) == 64 ? 1 : -1];
#define F3D_ALLREGS "q0", "q1", "q2", "q3", "q4", "q5", "q6", "q7", "q8", "q9", "q10", "q11", "q12", "q13", "q14", "q15", "cc", "memory"
extern void f3d_rowa_gt(void) HIDDEN, f3d_rowa_ge(void) HIDDEN;
#define F3D_RB(n) extern void n(void) HIDDEN;
F3D_RB(f3d_rowb_w32) F3D_RB(f3d_rowb_wp) F3D_RB(f3d_rowb_w32g) F3D_RB(f3d_rowb_wpg) F3D_RB(f3d_rowb_c32) F3D_RB(f3d_rowb_cp)
F3D_RB(f3d_rowc_c32) F3D_RB(f3d_rowc_cp) F3D_RB(f3d_rowc_c32g) F3D_RB(f3d_rowc_cpg) F3D_RB(f3d_rowc_g32) F3D_RB(f3d_rowc_gp) F3D_RB(f3d_rowc_g32g) F3D_RB(f3d_rowc_gpg)
F3D_RB(f3d_rowb_c32g) F3D_RB(f3d_rowb_cpg) F3D_RB(f3d_rowb_g32) F3D_RB(f3d_rowb_gp) F3D_RB(f3d_rowb_g32g) F3D_RB(f3d_rowb_gpg)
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
#endif
static __attribute__((noinline)) int F3D_NAME(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, const int kind, const int alpha, u8 *ids)
{
    typedef void (*rowfn)(void);
    static const rowfn fb[5][4] = { { f3d_rowb_w32, f3d_rowb_wp, f3d_rowb_w32g, f3d_rowb_wpg }, { f3d_rowb_c32, f3d_rowb_cp, f3d_rowb_c32g, f3d_rowb_cpg },
                                    { f3d_rowb_g32, f3d_rowb_gp, f3d_rowb_g32g, f3d_rowb_gpg },
                                    { f3d_rowc_c32, f3d_rowc_cp, f3d_rowc_c32g, f3d_rowc_cpg }, { f3d_rowc_g32, f3d_rowc_gp, f3d_rowc_g32g, f3d_rowc_gpg } };
    static const s32 kk[4] = { 0, 1, 2, 3 }, kk2[4] = { 0, 1, 4, 9 };
    struct f3d_rec rec[66];
    u32 ec[528] __attribute__((aligned(16))), ed[528] __attribute__((aligned(16))), en = 0, *ecp = 0, *edp = 0;
    struct f3d_rc c;
    const u8 *tc = *(u8 *const *)(poly + 0xc);
    u32 attr = *(const u32 *)(poly + 4), pid = ((attr >> 24) & 63) << 24, tw = *(const unsigned short *)(tc + 0x24), th = *(const unsigned short *)(tc + 0x26);
    u8 ei[528] __attribute__((aligned(16))), *eip = 0;
    u32 rep = *(const unsigned short *)(poly + 2) & 15, ctl = *(const u32 *)(f3d_v3dx(rt) + 0x40), emark = alpha ? 0 : ctl & 32, r, flags = 0;
    int le = alpha ? 0 : rt == f3d_le_rt[0] || rt == f3d_le_rt[1];
    rowfn A = le ? f3d_rowa_ge : f3d_rowa_gt, B;
#ifdef F3D_HOLES
    const unsigned short *cut = f3d_cut(rt);
#endif
    if ((attr & 0x4000) || tw * th > 65536 || (alpha && ((attr & 0x800) || !(ctl & 8))))
        return -1;
    c.aref = (u8)*(const u32 *)(f3d_v3dx(rt) + 0x44);
    c.arw = (u32)c.aref << 24 | 0xffffff;
    c.fog = attr & 0x8000 ? 0x80 : 0;
    c.fogw = (u32)c.fog << 24;
    c.wm1 = (short)(tw - 1);
    c.hm1 = (short)(th - 1);
    c.wb = rep & 4 ? (short)tw : 0;
    c.hb = rep & 8 ? (short)th : 0;
    c.mode = (~rep) & 3;
    c.data = *(u8 *const *)(tc + 0xc);
    c.pal = *(u32 *const *)(tc + 0x10);
    c.lane[2] = (short)tw;
    c.lane[3] = c.lane[7] = 0;
    if (alpha) {
        vst1_u8(c.pa8, vdup_n_u8((u8)((attr >> 16) & 31)));
        vst1_u8(c.aref8, vdup_n_u8(c.aref));
        vst1_u8(c.pid8, vdup_n_u8((u8)(pid >> 24)));
        vst1_u8(c.fog8, vdup_n_u8(c.fog));
        c.pa31 = ((attr >> 16) & 31) == 31;
    }
    if (kind <= 1) {
        c.col.c[0] = (u8)(*(const unsigned short *)(edge + 0x420) >> 3);
        c.col.c[1] = (u8)(*(const unsigned short *)(edge + 0x422) >> 3);
        c.col.c[2] = (u8)(*(const unsigned short *)(edge + 0x582) >> 3);
    }
    B = fb[alpha ? 2 + kind : kind][(tc[0x2e] != 0) + (rep == 3 ? 0 : 2)];
    for (r = 0; r < height; r++, color += F3D_W, depth += F3D_W, edge += 4, ids += F3D_W) {
        u32 x0 = *(const unsigned short *)(edge + 1408), n = *(const unsigned short *)(edge + 1584), kfrom = 0, ne, *cp, *dp;
        u8 *ip = ids + x0;
        s32 w0 = *(const s32 *)edge, dw = *(const s32 *)(edge + 0xb0);
        if (r + F3D_AHEAD < height) {
            u32 xa = *(const unsigned short *)(edge + 1408 + F3D_AHEAD * 4);
            __builtin_prefetch(depth + F3D_AHEAD * F3D_W + xa);
            __builtin_prefetch(depth + F3D_AHEAD * F3D_W + xa + 16);
            __builtin_prefetch(color + F3D_AHEAD * F3D_W + xa, 1);
        }
        if (!n)
            continue;
        ne = n;
#ifdef F3D_HOLES
        if (cut) {
            kfrom = cut[r];
            if (cut[r + 32] < n)
                ne = cut[r + 32];
            if (kfrom >= ne)
                continue;
        }
#endif
        cp = color + x0;
        dp = depth + x0;
        if (r == height - 1 && x0 + ((n + 7) & ~7u) > F3D_W) {       /* (see f3d_v8.h: the row below can belong to the other core) */
            u32 k;
            en = n;
            ecp = cp; edp = dp;
            for (k = 0; k < n; k += 4) {
                vst1q_u32(ec + k, vld1q_u32(cp + k));
                vst1q_u32(ed + k, vld1q_u32(dp + k));
            }
            if (alpha) {
                eip = ip;
                for (k = 0; k < n; k += 8)
                    vst1_u8(ei + k, vld1_u8(ip + k));
                ip = ei;
            }
            cp = ec; dp = ed;
        }
        {
            u32 wl = (u32)(dw < 0 ? w0 + dw : w0), ad = (u32)(dw < 0 ? -dw : dw);
            if (n >= 5 && (u64)ad * n <= wl) {           /* t(k) = A k + B k^2, in 1 / 2^30 */
                float dwf = (float)dw, in = f3d_inv[n], C = dwf / ((float)w0 + 0.5f * dwf);
                int32x2_t AB = vcvt_n_s32_f32(vset_lane_f32(C * in * in, vdup_n_f32((1.0f - C) * in), 1), 30);
                register int32x4_t T __asm__("q0") = vmlaq_lane_s32(vmulq_lane_s32(vld1q_s32(kk), AB, 0), vld1q_s32(kk2), AB, 1);
                register int32x4_t E __asm__("q1") = vaddq_s32(vaddq_s32(vshlq_n_s32(vdupq_lane_s32(AB, 0), 2), vshlq_n_s32(vdupq_lane_s32(AB, 1), 4)),
                                                               vshlq_n_s32(vmulq_lane_s32(vld1q_s32(kk), AB, 1), 3));
                register int32x4_t F __asm__("q2") = vshlq_n_s32(vdupq_lane_s32(AB, 1), 5);
                register int32x4_t W __asm__("q3") = vdupq_n_s32(w0);
                register const u32 *r0 __asm__("r0");
                register struct f3d_rec *r1 __asm__("r1");
                register u32 r2 __asm__("r2"), r3 __asm__("r3"), r4 __asm__("r4"), fn __asm__("r12");
#ifdef F3D_HOLES
                if (kfrom) {                 /* m steps of 4 further on, the same as adding m times */
                    s32 m = (s32)(kfrom >> 2);
                    T = vmlaq_n_s32(vmlaq_n_s32(T, E, m), F, m * (m - 1) / 2);
                    E = vmlaq_n_s32(E, F, m);
                }
#endif
                r0 = dp + kfrom;
                r1 = rec;
                r2 = (ne - kfrom + 7) >> 3;
                r3 = (u32)dw;
                r4 = pid;
                fn = (u32)A;
                __asm__ volatile("blx %[fn]" : "+r"(r0), "+r"(r1), "+r"(r2), "+w"(T), "+w"(E), "+w"(F), "+w"(W), [fn] "+r"(fn) : "r"(r3), "r"(r4)
                                 : "lr", "q8", "q9", "q10", "q11", "q12", "q13", "q14", "q15", "cc", "memory");
            } else
                f3d_rowa_div(rec, dp + kfrom, w0, dw, n, kfrom, ne, pid, le);
        }
        if (ne & 7) {
            u64 *m = (u64 *)rec[(ne - 1 - kfrom) >> 3].m;
            *m &= (1ull << 8 * (ne & 7)) - 1;
        }
        {
            u32 uv0 = *(const u32 *)(edge + 704), duv = *(const u32 *)(edge + 880);
            s32 du = (short)duv, dv = (short)(duv >> 16);
            register struct f3d_rec *r0 __asm__("r0");
            register u32 *r1 __asm__("r1"), *r2 __asm__("r2");
            register u32 r3 __asm__("r3"), fn __asm__("r12");
            register struct f3d_rc *r4 __asm__("r4");
            c.U0 = ((s32)(short)uv0 << 15) + (du > 0 ? 0x400 : 0);
            c.V0 = ((s32)(short)(uv0 >> 16) << 15) + (dv > 0 ? 0x400 : 0);
            *(u32 *)(void *)c.lane = duv;
            if (kind == 2) {
                *(u32 *)(void *)c.col.c0 = *(const u32 *)(edge + 1056);
                c.col.c0[2] = *(const short *)(edge + 1410);
                *(u32 *)(void *)(c.lane + 4) = *(const u32 *)(edge + 1232);
                c.lane[6] = *(const short *)(edge + 1586);
                if (alpha)
                    vst1_s16(c.b0, vdup_n_s16(c.col.c0[2]));
            }
            if (alpha)
                c.idk = (u32)ip - ((u32)cp >> 2);
            r0 = rec;
            r1 = cp + kfrom;
            r2 = dp + kfrom;
            r3 = ((ne - kfrom + 7) >> 3) * 4;
            r4 = &c;
            fn = (u32)B;
            __asm__ volatile("blx %[fn]" : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3), [fn] "+r"(fn) : "r"(r4)
                             : "r5", "r6", "r7", "r8", "r9", "r10", "r11", "lr", F3D_ALLREGS);
            flags |= r3;
            if (emark && (r3 & 1)) {         /* edge marking: the first lo and the last hi pixels get 0x40 as the top byte */
                u32 lo = *(const unsigned short *)(edge + 1760), hi = *(const unsigned short *)(edge + 1762), i;
                if (lo > ne)
                    lo = ne;
                for (i = kfrom; i < lo; i++)
                    if (rec[(i - kfrom) >> 3].drawn[i & 7])
                        dp[i] |= 0x40000000;
                i = hi <= n ? n - hi : n;
                for (i = i < kfrom ? kfrom : i; i < ne; i++)
                    if (rec[(i - kfrom) >> 3].drawn[i & 7])
                        dp[i] |= 0x40000000;
            }
        }
    }
    if (en) {
        u32 k;
        for (k = 0; k + 4 <= en; k += 4) {
            vst1q_u32(ecp + k, vld1q_u32(ec + k));
            vst1q_u32(edp + k, vld1q_u32(ed + k));
        }
        for (; k < en; k++) {
            ecp[k] = ec[k];
            edp[k] = ed[k];
        }
        if (alpha)
            for (k = 0; k < en; k++)
                eip[k] = ei[k];
    }
#ifdef F3D_HOLES
    if (!(flags & 2))
        f3d_hole[rt == f3d_rts[1]] = 0;
#endif
    return flags & 1;
}
