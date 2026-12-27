/* ------------------------------------------------------------------ 20. high-res screen lines, put together once
   With the 3D at 512x384 DraStic composes every line of that screen 4 times, once per quarter of the pixels (even/odd
   column, upper/lower line): layer masks, 2D pixels, 6-bit planes, 3D over them, and the planes back to 32-bit pixels.
   Only the 3D differs between the 4. Here the 2D of the line is made once (and only when some of it shows) and the 4
   quarters go straight from the 3D picture to the screen. Same pixels. Lines with colour effects, translucent 3D over
   the 2D, display capture, brightness, 3D scroll or 2x captured layers stay with DraStic.
   DSFAST_L2X=0 off, 2 = DraStic draws, ours is compared. */
#include <arm_neon.h>
#ifndef HIDDEN
#define HIDDEN __attribute__((visibility("hidden")))
#endif
#define FN_L2X_LOOP   0x0804c058u     /* render_scanline_2d, just before the loop over the 4 quarters */
#define FN_CONV_32_2X 0x080bf1c4u
static u8 *l2x_dst;                              /* where this line of engine A goes */
static u8 *volatile l2x_done0, *volatile l2x_done1;   /* the 2 screen lines already written: not converted again */
static u32 l2x_t[256] __attribute__((aligned(16)));
static u32 l2x_m[256] __attribute__((aligned(16)));
static u8 l2x_pl[768] __attribute__((aligned(16)));
static u32 l2x_ref[1024] __attribute__((aligned(16)));
static int l2x_ref_on;

#define L2X_CONV(v) vorrq_u32(vshrq_n_u32(vreinterpretq_u32_u8(vrev32q_u8(vreinterpretq_u8_u32(v))), 6), ff)
/* everything 3D and opaque; 0 = some pixel was not (the caller draws the line again) */
static int l2x_all(u32 *d, const u32 *a)
{
    const uint32x4_t ff = vdupq_n_u32(0xff000000u), k = vdupq_n_u32(0x1f000000u);
    const u32 *b = a + 256;
    uint32x4_t acc = vdupq_n_u32(0);
    uint32x2_t r;
    int n = 32;
    do {
        uint32x4_t a0 = vld1q_u32(a), a1 = vld1q_u32(a + 4), b0 = vld1q_u32(b), b1 = vld1q_u32(b + 4);
        uint32x4x2_t o;
        __builtin_prefetch(a + 48);
        __builtin_prefetch(b + 48);
        acc = vorrq_u32(acc, veorq_u32(a0, k));
        acc = vorrq_u32(acc, veorq_u32(a1, k));
        acc = vorrq_u32(acc, veorq_u32(b0, k));
        acc = vorrq_u32(acc, veorq_u32(b1, k));
        o.val[0] = L2X_CONV(a0);
        o.val[1] = L2X_CONV(b0);
        vst2q_u32(d, o);
        o.val[0] = L2X_CONV(a1);
        o.val[1] = L2X_CONV(b1);
        vst2q_u32(d + 8, o);
        a += 8;
        b += 8;
        d += 16;
    } while (--n);
    r = vorr_u32(vget_low_u32(acc), vget_high_u32(acc));
    return !((vget_lane_u32(r, 0) | vget_lane_u32(r, 1)) >> 24);
}
/* 3D where it shows (l2x_m) and is there, the 2D (l2x_t) elsewhere; 0 = translucent 3D found */
static int l2x_mixed(u32 *d, const u32 *a)
{
    const uint32x4_t ff = vdupq_n_u32(0xff000000u), k = vdupq_n_u32(0x1f000000u);
    const u32 *b = a + 256, *t = l2x_t, *m = l2x_m;
    uint32x4_t bad = vdupq_n_u32(0);
    uint32x2_t r;
    int n = 64;
    do {
        uint32x4_t a0 = vld1q_u32(a), b0 = vld1q_u32(b), t0 = vld1q_u32(t), m0 = vld1q_u32(m);
        uint32x4_t va = vtstq_u32(a0, ff), vb = vtstq_u32(b0, ff);
        uint32x4x2_t o;
        bad = vorrq_u32(bad, vbicq_u32(va, vceqq_u32(vandq_u32(a0, ff), k)));
        bad = vorrq_u32(bad, vbicq_u32(vb, vceqq_u32(vandq_u32(b0, ff), k)));
        o.val[0] = vbslq_u32(vandq_u32(va, m0), L2X_CONV(a0), t0);
        o.val[1] = vbslq_u32(vandq_u32(vb, m0), L2X_CONV(b0), t0);
        vst2q_u32(d, o);
        a += 4;
        b += 4;
        t += 4;
        m += 4;
        d += 8;
    } while (--n);
    r = vorr_u32(vget_low_u32(bad), vget_high_u32(bad));
    return !(vget_lane_u32(r, 0) | vget_lane_u32(r, 1));
}
#define L2X_ENC ((void (*)(u8 *, u8 *, u8 *))0x080bec3cu)
#define L2X_SEL ((void (*)(u8 *, u8 *, u8 *, void *, void *, void *, u32))0x080462b0u)
/* sp: render_scanline_2d's frame; st: its aligned storage; v: the 2D engine. 1 = the line is done */
int dsfast_l2x_line(u32 *sp, u8 *st, u8 *v)
{
    static const u32 bit4[2][4] __attribute__((aligned(16))) = { { 1, 2, 4, 8 }, { 16, 32, 64, 128 } };
    const u32 *p3 = (const u32 *)sp[36 / 4];
    u8 *cap = (u8 *)sp[60 / 4], *vis = st + 3488, *set = st + 4288;
    u32 br = *(unsigned short *)(v + 134), win = *(u32 *)(v + 112), pitch = (*(u32 *)(v + 32) >> 3) * 4;
    u32 full = ~0u, *d0 = (u32 *)l2x_dst, *d1 = (u32 *)(l2x_dst + pitch), *w = (u32 *)vis;
    int i, j;
    if (!l2x_mode || !d0 || v[0x97] || !p3)
        return 0;
    if (l2x_skip) {                /* translucent 3D a few lines ago: the next ones will have it too */
        l2x_skip--;
        l2x_fall++;
        return 0;
    }
    if (sp[32 / 4] != 1 || sp[68 / 4] || sp[48 / 4] || sp[144 / 4] || sp[148 / 4] || (sp[28 / 4] & 15) ||
        ((win >> 16) & 3) != 1 || (((br >> 14) == 1 || (br >> 14) == 2) && (br & 31)) ||
        (cap && cap[0x2d] && sp[92 / 4] < cap[0x2c]) || ((int (*)(void))0x080a8a00u)() != 4) {
        l2x_other++;
        return 0;
    }
    if (l2x_mode == 2) {
        d0 = l2x_ref;
        d1 = l2x_ref + 512;
    }
    /* where the 3D would show if it were everywhere */
    for (i = 0; i < 8; i++)
        w[i] = (win & 0xe000) && (sp[140 / 4] & 1) ? ~((u32 *)(st + 3840))[i] : ~0u;
    L2X_ENC(v, vis, set);
    for (i = 0; i < 8; i++)
        full &= ((u32 *)set)[i];
    if (full == ~0u && l2x_all(d0, p3) && l2x_all(d1, p3 + 512)) {
        l2x_full++;
        goto done;
    }
    for (i = 0; i < 32; i++) {
        uint32x4_t b = vdupq_n_u32(set[i]);
        vst1q_u32(l2x_m + i * 8, vtstq_u32(b, vld1q_u32(bit4[0])));
        vst1q_u32(l2x_m + i * 8 + 4, vtstq_u32(b, vld1q_u32(bit4[1])));
    }
    /* the 2D without the 3D */
    for (i = 0; i < 8; i++)
        w[i] = 0;
    L2X_ENC(v, vis, set);
    L2X_SEL(v, l2x_pl, set, sp + 152 / 4, 0, 0, sp[140 / 4] & ~1u);
    for (j = 0; j < 256; j += 16) {
        uint8x16x4_t o;
        o.val[0] = vshlq_n_u8(vld1q_u8(l2x_pl + 512 + j), 2);
        o.val[1] = vshlq_n_u8(vld1q_u8(l2x_pl + 256 + j), 2);
        o.val[2] = vshlq_n_u8(vld1q_u8(l2x_pl + j), 2);
        o.val[3] = vdupq_n_u8(255);
        vst4q_u8((u8 *)(l2x_t + j), o);
    }
    if (!l2x_mixed(d0, p3) || !l2x_mixed(d1, p3 + 512)) {
        l2x_fall++;
        l2x_skip = 3;
        return 0;
    }
    l2x_mix++;
done:
    if (l2x_mode == 2) {
        l2x_ref_on = 1;
        return 0;
    }
    l2x_done0 = (u8 *)d0;
    l2x_done1 = (u8 *)d1;
    return 1;
}
/* render_scanline_color_convert_direct_32_2x */
static void l2x_convert(u8 *a, u8 *b, u8 *d)
{
    int n = 16;
    if (d == l2x_done0 || d == l2x_done1)
        return;
    do {
        uint8x16x2_t z0 = vzipq_u8(vshlq_n_u8(vld1q_u8(a + 512), 2), vshlq_n_u8(vld1q_u8(b + 512), 2));
        uint8x16x2_t z1 = vzipq_u8(vshlq_n_u8(vld1q_u8(a + 256), 2), vshlq_n_u8(vld1q_u8(b + 256), 2));
        uint8x16x2_t z2 = vzipq_u8(vshlq_n_u8(vld1q_u8(a), 2), vshlq_n_u8(vld1q_u8(b), 2));
        uint8x16x4_t o;
        o.val[3] = vdupq_n_u8(255);
        o.val[0] = z0.val[0];
        o.val[1] = z1.val[0];
        o.val[2] = z2.val[0];
        vst4q_u8(d, o);
        o.val[0] = z0.val[1];
        o.val[1] = z1.val[1];
        o.val[2] = z2.val[1];
        vst4q_u8(d + 64, o);
        a += 16;
        b += 16;
        d += 128;
    } while (--n);
}
/* mode 2: called after DraStic drew the line */
static void l2x_check(u8 *v, u8 *dst)
{
    u32 pitch = (*(u32 *)(v + 32) >> 3) * 4, bad = 0;
    int i;
    for (i = 0; i < 512; i++)
        bad |= (((u32 *)dst)[i] ^ l2x_ref[i]) | (((u32 *)(dst + pitch))[i] ^ l2x_ref[512 + i]);
    l2x_ref_on = 0;
    l2x_chk++;
    if (bad)
        l2x_bad++;
}
HIDDEN extern void dsfast_l2x_stub(void);
__asm__(
"   .text\n   .arm\n   .p2align 2\n   .hidden dsfast_l2x_stub\n   .hidden dsfast_l2x_line\n"
"   .global dsfast_l2x_stub\n   .type dsfast_l2x_stub, %function\ndsfast_l2x_stub:\n"
"   str lr, [sp, #112]\n"          /* the 2 instructions replaced */
"   str r2, [sp, #120]\n"
"   mov r0, sp\n"
"   mov r1, r4\n"
"   mov r2, r5\n"
"   bl dsfast_l2x_line\n"
"   cmp r0, #0\n"
"   movw r3, #0xc060\n"            /* the loop */
"   movwne r3, #0xc540\n"          /* after it */
"   movt r3, #0x0804\n"
"   bx r3\n"
);
static void l2x_init(void)
{
    const char *e = getenv("DSFAST_L2X");
    if (e)
        l2x_mode = e[0] - '0';
    if (!l2x_mode)
        return;
    if (*(u32 *)FN_L2X_LOOP != 0xe58de070u || *(u32 *)(FN_L2X_LOOP + 4) != 0xe58d2078u ||
        *(u32 *)FN_CONV_32_2X != 0xe92d4030u) {
        l2x_mode = 0;
        return;
    }
    patch(FN_L2X_LOOP, (void *)dsfast_l2x_stub);
    patch(FN_CONV_32_2X, (void *)l2x_convert);
}
