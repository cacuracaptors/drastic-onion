/* The fog of the DS in high resolution, while a bin goes from its own memory to the picture (video_3d_resolve_bin_fog_full_4x without
   edge marking). DraStic goes twice over each row: the weights of the fog out of the depths, then the colours, without asking
   for the memory ahead. Here once, with it, and 32 pixels without fog are only copied: 3.3 -> 1.1 ms per picture without fog in
   sight, 2.6 with fog everywhere (Trackmania DS: 12% of the time of its 3D). Same bits.
   d: depths, tb: 32 weights and their differences to the next one, par: shift | offset << 16, fc: the colour of the fog */
static void fog_row_4x(u32 *dst, const u32 *src, const u32 *d, const u8 *tb, u32 par, u32 fc)
{
    uint8x8x4_t B, S;
    uint16x8_t off = vdupq_n_u16((unsigned short)(par >> 16));
    int16x8_t sh = vdupq_n_s16((short)par);
    uint8x8_t f0 = vdup_n_u8((u8)fc), f1 = vdup_n_u8((u8)(fc >> 8)), f2 = vdup_n_u8((u8)(fc >> 16)), f3 = vdup_n_u8((u8)(fc >> 24)), m7 = vdup_n_u8(127);
    uint32x4_t keep = vdupq_n_u32(0x7fffffffu);
    u32 *odd = dst + 256, k, none = tb[0] == 0;
    static const u8 ix[32] = { 0, 8, 16, 24, 2, 10, 18, 26, 4, 12, 20, 28, 6, 14, 22, 30, 1, 9, 17, 25, 3, 11, 19, 27, 5, 13, 21, 29, 7, 15, 23, 31 };
    uint8x8_t e0 = vld1_u8(ix), e1 = vld1_u8(ix + 8), o0 = vld1_u8(ix + 16), o1 = vld1_u8(ix + 24);
    B.val[0] = vld1_u8(tb); B.val[1] = vld1_u8(tb + 8); B.val[2] = vld1_u8(tb + 16); B.val[3] = vld1_u8(tb + 24);
    S.val[0] = vld1_u8(tb + 32); S.val[1] = vld1_u8(tb + 40); S.val[2] = vld1_u8(tb + 48); S.val[3] = vld1_u8(tb + 56);
    for (k = 0; k < 512; k += 32, src += 32, d += 32, dst += 16, odd += 16) {
        uint16x8_t x[4], any;
        u32 i;
        __builtin_prefetch(src + 48); __builtin_prefetch(src + 48 + 16);
        __builtin_prefetch(d + 48); __builtin_prefetch(d + 48 + 16);
        for (i = 0; i < 4; i++)
            x[i] = vqsubq_u16(vbicq_u16(vcombine_u16(vshrn_n_u32(vld1q_u32(d + i * 8), 9), vshrn_n_u32(vld1q_u32(d + i * 8 + 4), 9)), vdupq_n_u16(0x8000)), off);
        any = vorrq_u16(vorrq_u16(x[0], x[1]), vorrq_u16(x[2], x[3]));
        if (none && !vget_lane_u64(vreinterpret_u64_u16(vorr_u16(vget_low_u16(any), vget_high_u16(any))), 0)) {
            uint32x4x2_t a = vld2q_u32(src), b = vld2q_u32(src + 8), c = vld2q_u32(src + 16), e = vld2q_u32(src + 24);
            vst1q_u32(dst, vandq_u32(a.val[0], keep)); vst1q_u32(dst + 4, vandq_u32(b.val[0], keep));
            vst1q_u32(dst + 8, vandq_u32(c.val[0], keep)); vst1q_u32(dst + 12, vandq_u32(e.val[0], keep));
            vst1q_u32(odd, vandq_u32(a.val[1], keep)); vst1q_u32(odd + 4, vandq_u32(b.val[1], keep));
            vst1q_u32(odd + 8, vandq_u32(c.val[1], keep)); vst1q_u32(odd + 12, vandq_u32(e.val[1], keep));
            continue;
        }
        for (i = 0; i < 4; i++) {
            int16x8_t y = vqshlq_s16(vreinterpretq_s16_u16(x[i]), sh), fr = vbicq_s16(y, vdupq_n_s16((short)0xfc00));
            uint8x8_t ix = vshr_n_u8(vreinterpret_u8_s8(vshrn_n_s16(y, 8)), 2), w, fg;
            int8x8_t nw;
            uint8x8x4_t c = vld4_u8((const u8 *)(src + i * 8));
            w = vadd_u8(vtbl4_u8(B, ix), vreinterpret_u8_s8(vmovn_s16(vqdmulhq_s16(vshll_n_s8(vreinterpret_s8_u8(vtbl4_u8(S, ix)), 5), fr))));
            fg = vcgt_u8(c.val[3], m7);
            nw = vreinterpret_s8_u8(vand_u8(vadd_u8(vreinterpret_u8_s8(vneg_s8(vreinterpret_s8_u8(w))), vceq_u8(w, m7)), fg));
            c.val[3] = vand_u8(c.val[3], m7);
/* (added in pairs of pixels, as DraStic does: the carry of the first goes into the second) */
#define FOG1(j, f) c.val[j] = vreinterpret_u8_u16(vadd_u16(vreinterpret_u16_u8(c.val[j]), vreinterpret_u16_s8(vshrn_n_s16(vmull_s8(vreinterpret_s8_u8(vsub_u8(c.val[j], f)), nw), 7))))
            FOG1(0, f0); FOG1(1, f1); FOG1(2, f2); FOG1(3, f3);
#undef FOG1
            /* (vtbl: 2 cycles for each 2 pixels, against 26 of vzip and vuzp for 8) */
            vst1q_u8((u8 *)(dst + i * 4), vcombine_u8(vtbl4_u8(c, e0), vtbl4_u8(c, e1)));
            vst1q_u8((u8 *)(odd + i * 4), vcombine_u8(vtbl4_u8(c, o0), vtbl4_u8(c, o1)));
        }
    }
}
HIDDEN void fog_bin_4x(u32 *dst, const u32 *src, const u32 *d, const u8 *tb, u32 par, u32 fc)
{
    u32 y;
    for (y = 0; y < 32; y++, dst += 512, src += 512, d += 512)
        fog_row_4x(dst, src, d, tb, par, fc);
}
/* The same with edge marking (Spirit Tracks: 7% of the time of its 3D): there DraStic puts the fog on the rows of the bin itself, before the outlines.
   The first of its two functions only leaves here what the second one needs (in the room for the weights), and the second does both. */
typedef struct { const u32 *d; const u8 *tb; u32 par; } fog_note;
HIDDEN void fog_weights_4x(const u32 *d, u8 *tmp, const u8 *tb, u32 par)
{
    u32 from = (u32)__builtin_return_address(0);
    if (from >= 0x080770d0u && from < 0x08077594u) {
        fog_note *n = (fog_note *)tmp;
        n->d = d;
        n->tb = tb;
        n->par = par;
        return;
    }
    {
        uint8x8x4_t B, S;
        uint16x8_t off = vdupq_n_u16((unsigned short)(par >> 16));
        int16x8_t sh = vdupq_n_s16((short)par);
        u32 k;
        B.val[0] = vld1_u8(tb); B.val[1] = vld1_u8(tb + 8); B.val[2] = vld1_u8(tb + 16); B.val[3] = vld1_u8(tb + 24);
        S.val[0] = vld1_u8(tb + 32); S.val[1] = vld1_u8(tb + 40); S.val[2] = vld1_u8(tb + 48); S.val[3] = vld1_u8(tb + 56);
        for (k = 0; k < 512; k += 8) {
            uint16x8_t x = vqsubq_u16(vbicq_u16(vcombine_u16(vshrn_n_u32(vld1q_u32(d + k), 9), vshrn_n_u32(vld1q_u32(d + k + 4), 9)), vdupq_n_u16(0x8000)), off);
            int16x8_t y = vqshlq_s16(vreinterpretq_s16_u16(x), sh), fr = vbicq_s16(y, vdupq_n_s16((short)0xfc00));
            uint8x8_t ix = vshr_n_u8(vreinterpret_u8_s8(vshrn_n_s16(y, 8)), 2);
            __builtin_prefetch(d + k + 48);
            vst1_u8(tmp + k, vadd_u8(vtbl4_u8(B, ix), vreinterpret_u8_s8(vmovn_s16(vqdmulhq_s16(vshll_n_s8(vreinterpret_s8_u8(vtbl4_u8(S, ix)), 5), fr)))));
        }
    }
}
HIDDEN void fog_modulate_4x(u32 *dst, const u32 *src, const u8 *tmp, u32 fc)
{
    const fog_note *n = (const fog_note *)tmp;
    const u32 *d = n->d;
    const u8 *tb = n->tb;
    u32 par = n->par, k, none = tb[0] == 0;
    static const u8 ix[16] = { 0, 8, 16, 24, 1, 9, 17, 25, 4, 12, 20, 28, 5, 13, 21, 29 };
    uint8x8_t t0 = vld1_u8(ix), t4 = vld1_u8(ix + 8), two = vdup_n_u8(2);
    uint8x8x4_t B, S;
    uint16x8_t off = vdupq_n_u16((unsigned short)(par >> 16));
    int16x8_t sh = vdupq_n_s16((short)par);
    uint8x8_t f0 = vdup_n_u8((u8)fc), f1 = vdup_n_u8((u8)(fc >> 8)), f2 = vdup_n_u8((u8)(fc >> 16)), f3 = vdup_n_u8((u8)(fc >> 24)), m7 = vdup_n_u8(127);
    uint32x4_t keep = vdupq_n_u32(0x7fffffffu);
    B.val[0] = vld1_u8(tb); B.val[1] = vld1_u8(tb + 8); B.val[2] = vld1_u8(tb + 16); B.val[3] = vld1_u8(tb + 24);
    S.val[0] = vld1_u8(tb + 32); S.val[1] = vld1_u8(tb + 40); S.val[2] = vld1_u8(tb + 48); S.val[3] = vld1_u8(tb + 56);
    for (k = 0; k < 512; k += 16, src += 16, d += 16, dst += 16) {
        uint16x8_t x[2], any;
        uint32x4_t top;
        uint32x4_t s0 = vld1q_u32(src), s1 = vld1q_u32(src + 4), s2 = vld1q_u32(src + 8), s3 = vld1q_u32(src + 12);
        u32 i;
        __builtin_prefetch(src + 48);
        __builtin_prefetch(d + 48);
        for (i = 0; i < 2; i++)
            x[i] = vqsubq_u16(vbicq_u16(vcombine_u16(vshrn_n_u32(vld1q_u32(d + i * 8), 9), vshrn_n_u32(vld1q_u32(d + i * 8 + 4), 9)), vdupq_n_u16(0x8000)), off);
        /* (nothing to do: none beyond where the fog begins, or none of a polygon with fog) */
        top = vorrq_u32(vorrq_u32(s0, s1), vorrq_u32(s2, s3));
        any = none ? vorrq_u16(x[0], x[1]) : vdupq_n_u16(1);
        {
            uint32x2_t a = vreinterpret_u32_u16(vorr_u16(vget_low_u16(any), vget_high_u16(any))), t = vorr_u32(vget_low_u32(top), vget_high_u32(top));
            uint32x2x2_t z = vtrn_u32(a, t);
            u64 q = vget_lane_u64(vreinterpret_u64_u32(vorr_u32(z.val[0], z.val[1])), 0);   /* low: any, high: top */
            if (!(u32)q || !(q >> 63)) {
                if (q >> 63) {
                    vst1q_u32(dst, vandq_u32(s0, keep)); vst1q_u32(dst + 4, vandq_u32(s1, keep));
                    vst1q_u32(dst + 8, vandq_u32(s2, keep)); vst1q_u32(dst + 12, vandq_u32(s3, keep));
                }
                continue;                      /* (dst is src) */
            }
        }
        for (i = 0; i < 2; i++) {
            int16x8_t y = vqshlq_s16(vreinterpretq_s16_u16(x[i]), sh), fr = vbicq_s16(y, vdupq_n_s16((short)0xfc00));
            uint8x8_t ix = vshr_n_u8(vreinterpret_u8_s8(vshrn_n_s16(y, 8)), 2), w, fg;
            int8x8_t nw;
            uint8x8x4_t c = vld4_u8((const u8 *)(src + i * 8));
            w = vadd_u8(vtbl4_u8(B, ix), vreinterpret_u8_s8(vmovn_s16(vqdmulhq_s16(vshll_n_s8(vreinterpret_s8_u8(vtbl4_u8(S, ix)), 5), fr))));
            fg = vcgt_u8(c.val[3], m7);
            nw = vreinterpret_s8_u8(vand_u8(vadd_u8(vreinterpret_u8_s8(vneg_s8(vreinterpret_s8_u8(w))), vceq_u8(w, m7)), fg));
            c.val[3] = vand_u8(c.val[3], m7);
#define FOG1(j, f) c.val[j] = vreinterpret_u8_u16(vadd_u16(vreinterpret_u16_u8(c.val[j]), vreinterpret_u16_s8(vshrn_n_s16(vmull_s8(vreinterpret_s8_u8(vsub_u8(c.val[j], f)), nw), 7))))
            FOG1(0, f0); FOG1(1, f1); FOG1(2, f2); FOG1(3, f3);
#undef FOG1
            vst1q_u8((u8 *)(dst + i * 8), vcombine_u8(vtbl4_u8(c, t0), vtbl4_u8(c, vadd_u8(t0, two))));
            vst1q_u8((u8 *)(dst + i * 8 + 4), vcombine_u8(vtbl4_u8(c, t4), vtbl4_u8(c, vadd_u8(t4, two))));
        }
    }
}
