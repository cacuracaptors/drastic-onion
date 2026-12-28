static void gl_light_3(u8 *sp, unsigned short *out)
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
    u32 big = ((u32)(m[0] + (1 << 20)) | (u32)(m[1] + (1 << 20)) | (u32)(m[2] + (1 << 20)) | (u32)(m[4] + (1 << 20)) | (u32)(m[5] + (1 << 20)) |
               (u32)(m[6] + (1 << 20)) | (u32)(m[8] + (1 << 20)) | (u32)(m[9] + (1 << 20)) | (u32)(m[10] + (1 << 20))) >> 21;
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
        if (!big) {
#define R32(a, b, c) vshrq_n_s32(vaddq_s32(vaddq_s32(vmulq_n_s32(nx, m[a]), vmulq_n_s32(ny, m[b])), vmulq_n_s32(nz, m[c])), 12)
            X = R32(0, 4, 8); Y = R32(1, 5, 9); Zv = R32(2, 6, 10);
        } else {
#define GLROW3(a, b, c) vcombine_s32(vshrn_n_s64(vmlal_n_s32(vmlal_n_s32(vmull_n_s32(nxl, m[a]), nyl, m[b]), nzl, m[c]), 12), \
                                    vshrn_n_s64(vmlal_n_s32(vmlal_n_s32(vmull_n_s32(nxh, m[a]), nyh, m[b]), nzh, m[c]), 12))
        X = GLROW3(0, 4, 8);
        Y = GLROW3(1, 5, 9);
        Zv = GLROW3(2, 6, 10);
        }
        for (l = 0; l < 4; l++) {
            s32 *Ll = L + 3 * l;
            unsigned short *cl = lc + 3 * l;
            int32x4_t d, sp4, sq, spec;
            uint32x4_t neg;
            if (!((mask >> l) & 1))
                continue;
            d = vaddq_s32(vaddq_s32(vshrq_n_s32(vmulq_n_s32(Y, Ll[1]), 9), vshrq_n_s32(vmulq_n_s32(X, Ll[0]), 9)), vshrq_n_s32(vmulq_n_s32(Zv, Ll[2]), 9));
            d = vmaxq_s32(d, z);
            ar = vmlaq_n_u32(ar, vreinterpretq_u32_s32(d), cl[0]);
            ag = vmlaq_n_u32(ag, vreinterpretq_u32_s32(d), cl[1]);
            ab = vmlaq_n_u32(ab, vreinterpretq_u32_s32(d), cl[2]);
            if (!(cl[12] | cl[13] | cl[14]))
                continue;                      /* no shine in this material: nothing to add */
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
            ar = vmlaq_n_u32(ar, vreinterpretq_u32_s32(spec), cl[12]);
            ag = vmlaq_n_u32(ag, vreinterpretq_u32_s32(spec), cl[13]);
            ab = vmlaq_n_u32(ab, vreinterpretq_u32_s32(spec), cl[14]);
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
