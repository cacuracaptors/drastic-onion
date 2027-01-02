/* The fog of the DS in high resolution, while a bin goes from its own memory to the picture (video_3d_resolve_bin_fog_full_4x without
   edge marking). DraStic goes twice over each row: the weights of the fog out of the depths, then the colours, without asking
   for the memory ahead. Here once, with it, and 32 pixels without fog are only copied: 3.3 -> 1.1 ms per picture without fog in
   sight, 2.6 with fog everywhere (Trackmania DS: 12% of the time of its 3D). Same bits.
   d: depths, tb: 32 weights and their differences to the next one, par: shift | offset << 16, fc: the colour of the fog */
struct fog_k {                               /* (the places are known to f3d_rows.S) */
    u8 b[32], s[32], f[4][8], m7[8], ia[8], ib[8], add[8];
    unsigned short off[8];
    short sh[8];
    u32 none;
} __attribute__((aligned(16)));
extern void fog_row_split(u32 *, const u32 *, const u32 *, const struct fog_k *) HIDDEN, fog_row_same(u32 *, const u32 *, const u32 *, const struct fog_k *) HIDDEN;
static void fog_ready(struct fog_k *k, const u8 *tb, u32 par, u32 fc, int split)
{
    static const u8 ix[2][16] = { { 0, 8, 16, 24, 1, 9, 17, 25, 4, 12, 20, 28, 5, 13, 21, 29 }, { 0, 8, 16, 24, 2, 10, 18, 26, 4, 12, 20, 28, 6, 14, 22, 30 } };
    u32 i;
    vst1q_u8(k->b, vld1q_u8(tb));
    vst1q_u8(k->b + 16, vld1q_u8(tb + 16));
    vst1q_u8(k->s, vld1q_u8(tb + 32));
    vst1q_u8(k->s + 16, vld1q_u8(tb + 48));
    for (i = 0; i < 4; i++)
        vst1_u8(k->f[i], vdup_n_u8((u8)(fc >> 8 * i)));
    vst1_u8(k->m7, vdup_n_u8(127));
    vst1q_u8(k->ia, vld1q_u8(ix[split]));
    vst1_u8(k->add, vdup_n_u8(split ? 1 : 2));
    vst1q_u16(k->off, vdupq_n_u16((unsigned short)(par >> 16)));
    vst1q_s16(k->sh, vdupq_n_s16((short)par));
    k->none = tb[0] == 0;
}
HIDDEN void fog_bin_4x(u32 *dst, const u32 *src, const u32 *d, const u8 *tb, u32 par, u32 fc)
{
    struct fog_k k;
    u32 y;
    fog_ready(&k, tb, par, fc, 1);
    for (y = 0; y < 32; y++, dst += 512, src += 512, d += 512)
        fog_row_split(dst, src, d, &k);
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
    const fog_note n = *(const fog_note *)tmp;
    struct fog_k k;
    fog_ready(&k, n.tb, n.par, fc, 0);
    fog_row_same(dst, src, n.d, &k);
}
