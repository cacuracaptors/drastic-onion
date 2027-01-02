/* ------------------------------------------------------------------ 56. display capture mixed with a picture of the video memory
   (the opening of Pokemon White: 7% of the emulation's time). DraStic went pixel by pixel; the same sums, 16 at once.
   o: +32 the picture to mix with (0: none), +40 pixels, +48 +49 how much of each, in 16ths. Same bits (onion/bench/capture_test.c) */
static inline __attribute__((always_inline)) void cap_mix(unsigned short *d, const unsigned short *b, uint8x16_t r, uint8x16_t g, uint8x16_t bl, uint8x8_t ea, uint16_t eb, int mix)
{
    u32 h;
    for (h = 0; h < 2; h++) {
        uint16x8_t x = vmull_u8(h ? vget_high_u8(r) : vget_low_u8(r), ea), y = vmull_u8(h ? vget_high_u8(g) : vget_low_u8(g), ea),
                   z = vmull_u8(h ? vget_high_u8(bl) : vget_low_u8(bl), ea);
        if (mix) {
            uint16x8_t p = vld1q_u16(b + h * 8), c31 = vdupq_n_u16(31);
            x = vmlaq_n_u16(x, vandq_u16(p, c31), eb);
            y = vmlaq_n_u16(y, vandq_u16(vshrq_n_u16(p, 5), c31), eb);
            z = vmlaq_n_u16(z, vandq_u16(vshrq_n_u16(p, 10), c31), eb);
            x = vminq_u16(vshrq_n_u16(x, 5), c31);
            y = vminq_u16(vshrq_n_u16(y, 5), c31);
            z = vminq_u16(vshrq_n_u16(z, 5), c31);
        } else {
            x = vshrq_n_u16(x, 5);
            y = vshrq_n_u16(y, 5);
            z = vshrq_n_u16(z, 5);
        }
        x = vorrq_u16(vorrq_u16(x, vshlq_n_u16(y, 5)), vorrq_u16(vshlq_n_u16(z, 10), vdupq_n_u16(0x8000)));
        vst1q_u16(d + h * 8, x);
    }
}
/* the line in three planes of 256 (r, g, b) */
static void cap_blended(const u8 *o, unsigned short *d, const unsigned short *b, const u8 *a)
{
    u32 i, n = *(const unsigned short *)(o + 40);
    uint8x8_t ea = vdup_n_u8(o[48]);
    uint16_t eb = (uint16_t)(o[49] * 2);
    if (o[48] == 16 && !o[49]) {
        ((void (*)(const u8 *, unsigned short *, const u8 *))0x080c0b88u)(o, d, a);
        return;
    }
    if (*(const u32 *)(o + 32))
        for (i = 0; i < n; i += 16)
            cap_mix(d + i, b + i, vld1q_u8(a + i), vld1q_u8(a + 256 + i), vld1q_u8(a + 512 + i), ea, eb, 1);
    else
        for (i = 0; i < n; i += 16)
            cap_mix(d + i, 0, vld1q_u8(a + i), vld1q_u8(a + 256 + i), vld1q_u8(a + 512 + i), ea, 0, 0);
}
/* the 3D alone, 32 bits a pixel */
static void cap_blended_3d(const u8 *o, unsigned short *d, const unsigned short *b, const u8 *a)
{
    u32 i, n = *(const unsigned short *)(o + 40);
    uint8x8_t ea = vdup_n_u8(o[48]);
    uint16_t eb = (uint16_t)(o[49] * 2);
    if (o[48] == 16 && !o[49]) {
        ((void (*)(const u8 *, unsigned short *, const u8 *))0x080c0c48u)(o, d, a);
        return;
    }
    for (i = 0; i < n; i += 16) {
        uint8x16x4_t p = vld4q_u8(a + i * 4);
        if (b)
            cap_mix(d + i, b + i, p.val[0], p.val[1], p.val[2], ea, eb, 1);
        else
            cap_mix(d + i, 0, p.val[0], p.val[1], p.val[2], ea, 0, 0);
    }
}
