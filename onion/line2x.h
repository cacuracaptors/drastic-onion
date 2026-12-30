/* ------------------------------------------------------------------ 20. high-res screen lines, put together once
   With the 3D at 512x384 DraStic composes every line of that screen 4 times, once per quarter of the pixels (even/odd
   column, upper/lower line): layer masks, 2D pixels, 6-bit planes, 3D over them, and the planes back to 32-bit pixels.
   Only the 3D differs between the 4. Here the 2D of the line is made once (and only when some of it shows) and the 4
   quarters go straight from the 3D picture to the screen. Same pixels. Lines that a colour effect changes, translucent 3D over
   the 2D, captures that blend, brightness, 3D scroll or 2x captured layers stay with DraStic. (Same pixels but one: a
   colour of 64, one over the maximum, which highlights and fog give now and then, came out black; here it is 63.)
   DSFAST_L2X=0 off, 2 = DraStic draws, ours is compared. */
#include <arm_neon.h>
#ifndef HIDDEN
#define HIDDEN __attribute__((visibility("hidden")))
#endif
#define FN_L2X_LOOP   0x0804c058u     /* render_scanline_2d, just before the loop over the 4 quarters */
#define FN_CONV_32_2X 0x080bf1c4u
static u8 *l2x_dst;                              /* where this line of engine A goes */
static u8 *volatile l2x_done0, *volatile l2x_done1;   /* the 2 screen lines already written: not converted again */
static u8 l2x_m[256] __attribute__((aligned(16)));
static u8 l2x_pl[768] __attribute__((aligned(16)));
static u32 l2x_ref[1024] __attribute__((aligned(16)));
static int l2x_ref_on;
static u8 l2x_t2[256] __attribute__((aligned(16)));    /* where the 2D is of a layer that translucent 3D mixes with */
static int l2x_trm = 1, l2x_tr;                        /* TEST: DSFAST_L2T=0 off; lines left to try first as translucent */
static u32 l2x_ntr, l2x_nfx;
u32 l2x_nfx_log(void) { return l2x_nfx; }
u32 l2x_ntr_log(void) { return l2x_ntr; }

/* the 2 loops: line2x_draw.h, compiled with the drawing (f3d_draw.c) */
HIDDEN extern int dsfast_l2x_all(u8 *d, const u8 *a);
HIDDEN extern int dsfast_l2x_mixed(u8 *d, const u8 *a, const u8 *t, const u8 *m);
HIDDEN extern int dsfast_l2x_trans(u8 *d, const u8 *a, const u8 *t, const u8 *m, const u8 *t2);
HIDDEN extern int dsfast_l2x_fx(u8 *d, const u8 *a, const u8 *x);
HIDDEN extern void dsfast_l2x_cap(const u8 *d0, const u8 *d1, unsigned short *lo, unsigned short *hi);
#define L2X_CAP3D ((void (*)(u8 *, unsigned short *, const u8 *))0x080c0c48u)   /* render_scanline_capture_direct_3d */
static unsigned short l2x_cref[1024] __attribute__((aligned(16))), *l2x_clo, *l2x_chi;
#define L2X_ENC ((void (*)(u8 *, u8 *, u8 *))0x080bec3cu)
#define L2X_SEL ((void (*)(u8 *, u8 *, u8 *, void *, void *, void *, u32))0x080462b0u)
#define L2X_BLE ((void (*)(u8 *, u8 *, u32, u32))0x080becf8u)       /* render_scanline_select_blend_enable */
/* l2x_t2, from the layers the 2D of the line is made of (set). With BLDCNT set to fade, translucent 3D counts as opaque */
static int l2x_second(u8 *set, u32 on, u32 t)
{
    static const u8 bit8[16] __attribute__((aligned(16))) = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    static u8 e[32] __attribute__((aligned(16)));
    int i;
    if (!l2x_trm)
        return 0;
    if ((t >> 6 & 3) > 1) {
        __builtin_memset(l2x_t2, 0, sizeof l2x_t2);
        return 1;
    }
    L2X_BLE(e, set, on, t >> 8 & 63);
    for (i = 0; i < 32; i += 2)
        vst1q_u8(l2x_t2 + i * 8, vtstq_u8(vcombine_u8(vdup_n_u8(e[i]), vdup_n_u8(e[i + 1])), vld1q_u8(bit8)));
    return 1;
}
/* Does a colour effect change this line? f: 4 = blending (BLDCNT mode 1, with layers on both sides), 8 = fading, 1 = translucent sprites;
   t: BLDCNT, the first layers in bits 0-5 and the second ones in 8-13; on: the layers with something in the line. Many games
   leave the blending on all the time (New Super Mario Bros, Mario & Luigi, Pokemon Black, LEGO Batman), but it needs a pixel
   of a first layer right over one of a second layer, and DraStic, as the DS, never blends an opaque pixel of the 3D (layer 0)
   this way; the lines with translucent 3D go to DraStic further on */
static int l2x_effect(u32 f, u32 t, u32 on)
{
    u32 a, b;
    if (f != 4)
        return f != 0;
    on = (on & 31) | 32;                         /* the backdrop is always there */
    a = t & on & 62;
    b = t >> 8 & on;
    return a && b && !(a == b && !(a & (a - 1)));
}
/* The line has blending: DraStic itself puts it together twice, as if the 3D were everywhere and opaque, and as if there were none, and
   what it used (the two layers of each pixel and how much of each) gives the line for any 3D: dsfast_l2x_fx. */
static u8 l2x_xt[2560] __attribute__((aligned(16)));
static u32 l2x_xtr, l2x_fxtr;                    /* the 2 of the table; the one the last line needed */
static int l2x_fxm = 1;                          /* TEST: DSFAST_L2F=0 off */
#define L2X_COMP ((void (*)(u8 *, u8 *, u8 *, void *, const void *, const void *, u32, u32, u32, u32))0x08049080u)    /* render_scanline_2d_composite */
static void l2x_bits(u8 *d, const u8 *s)
{
    static const u8 bit8[16] __attribute__((aligned(16))) = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    int i;
    for (i = 0; i < 32; i += 2)
        vst1q_u8(d + i * 8, vtstq_u8(vcombine_u8(vdup_n_u8(s[i]), vdup_n_u8(s[i + 1])), vld1q_u8(bit8)));
}
/* tr: with translucent 3D in the line (r7 of the original, 2). 0: the 3D itself is a first layer of the blending, not done here */
static int l2x_table(u32 *sp, u8 *st, u8 *v, u32 win, u32 tr)
{
    static u32 full[256] __attribute__((aligned(16)));
    static u8 out[768] __attribute__((aligned(16))), sec[256] __attribute__((aligned(16)));
    u32 *w = (u32 *)(st + 3488), f = sp[28 / 4] | tr;
    uint8x16_t odd = vdupq_n_u8(0);
    u8 *x = l2x_xt;
    int i, j;
    if (!full[0])
        for (i = 0; i < 256; i++)
            full[i] = 0x1f000000u;
    for (i = 0; i < 8; i++)
        w[i] = 0;
    __builtin_memcpy(st + 4032, st + 3216, 256);           /* the sprites' own; the 3D puts its own over it */
    L2X_COMP(v, x + 768, st, sp + 152 / 4, full, st + 4032, sp[140 / 4], sp[44 / 4], f, sp[92 / 4]);
    for (i = 0; i < 8; i++)
        w[i] = (win & 0xe000) && (sp[140 / 4] & 1) ? ~((u32 *)(st + 3840))[i] : ~0u;
    __builtin_memcpy(st + 4032, st + 3216, 256);
    L2X_COMP(v, out, st, sp + 152 / 4, full, st + 4032, sp[140 / 4], sp[44 / 4], f, sp[92 / 4]);
    l2x_bits(x + 1536, st + 5056);               /* first layer: the 3D */
    l2x_bits(sec, st + 5248);                    /* second layer: the 3D */
    if ((sp[44 / 4] >> 6 & 3) > 1)
        __builtin_memset(x + 1792, 0, 256);
    else
        l2x_bits(x + 1792, st + 7008);           /* the second layer is one that BLDCNT mixes */
    for (i = 0; i < 256; i += 16) {
        uint8x16_t m = vld1q_u8(x + 1536 + i), s = vld1q_u8(sec + i);
        odd = vorrq_u8(odd, vandq_u8(m, veorq_u8(vld1q_u8(st + 4288 + i), vdupq_n_u8(32))));
        vst1q_u8(x + 2048 + i, vandq_u8(s, vld1q_u8(st + 4544 + i)));
        vst1q_u8(x + 2304 + i, vbslq_u8(s, vld1q_u8(st + 4288 + i), vdupq_n_u8(32)));
        for (j = 0; j < 768; j += 256)
            vst1q_u8(x + j + i, vbslq_u8(m, vld1q_u8(st + 6208 + j + i), vbslq_u8(s, vld1q_u8(st + 5440 + j + i), vld1q_u8(out + j + i))));
    }
    l2x_xtr = tr;
    {
        uint8x8_t r = vorr_u8(vget_low_u8(odd), vget_high_u8(odd));
        return !vget_lane_u32(vreinterpret_u32_u8(vpmax_u8(r, r)), 0);
    }
}
/* sp: render_scanline_2d's frame; st: its aligned storage; v: the 2D engine. 1 = the line is done */
int dsfast_l2x_line(u32 *sp, u8 *st, u8 *v)
{
    static const u8 bit8[16] __attribute__((aligned(16))) = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    const u32 *p3 = (const u32 *)sp[36 / 4];
    u8 *cap = (u8 *)sp[60 / 4], *vis = st + 3488, *set = st + 4288;
    u32 br = *(unsigned short *)(v + 134), win = *(u32 *)(v + 112), pitch = (*(u32 *)(v + 32) >> 3) * 4;
    u32 full = ~0u, *d0 = (u32 *)l2x_dst, *d1 = (u32 *)(l2x_dst + pitch), *w = (u32 *)vis;
    int i, j, cp = cap && cap[0x2d] && sp[92 / 4] < cap[0x2c];     /* the line is also captured */
    if (!l2x_mode || !d0 || v[0x97] || !p3)
        return 0;
    if (l2x_skip) {                /* translucent 3D a few lines ago: the next ones will have it too */
        l2x_skip--;
        l2x_fall++;
        return 0;
    }
    i = sp[32 / 4] != 1 ? 1 : sp[68 / 4] ? 2 : sp[48 / 4] || sp[144 / 4] || sp[148 / 4] ? 3 : l2x_effect(sp[28 / 4] & 15, sp[44 / 4], sp[140 / 4]) ? 4 :
        ((win >> 16) & 3) != 1 || (((br >> 14) == 1 || (br >> 14) == 2) && (br & 31)) ? 5 :
        cp && (cap[0x2f] || cap[0x2d] > 2 || *(unsigned short *)(cap + 0x28) != 256 || !*(u32 *)(cap + 0x14) || !*(u32 *)(cap + 0x18)) ? 6 : ((int (*)(void))0x080a8a00u)() != 4 ? 7 : 0;
    if (i == 4 && l2x_fxm && (sp[28 / 4] & 7) && !(sp[28 / 4] & 8) && !(((br >> 14) == 1 || (br >> 14) == 2) && (br & 31)) && ((win >> 16) & 3) == 1 &&
        !(cp && (cap[0x2f] || cap[0x2d] > 2 || *(unsigned short *)(cap + 0x28) != 256 || !*(u32 *)(cap + 0x14) || !*(u32 *)(cap + 0x18))) && ((int (*)(void))0x080a8a00u)() == 4) {
        if (l2x_mode == 2) {
            d0 = l2x_ref;
            d1 = l2x_ref + 512;
        }
        j = l2x_table(sp, st, v, win, l2x_fxtr) ? dsfast_l2x_fx((u8 *)d0, (const u8 *)p3, l2x_xt) | dsfast_l2x_fx((u8 *)d1, (const u8 *)(p3 + 512), l2x_xt) << 2 : -1;
        if (j > 0 && j < 15) {
            j = -1;                              /* only some quarters: DraStic */
        } else if (j >= 0 && (j ? 2u : 0) != l2x_fxtr) {
            l2x_fxtr ^= 2;                       /* the other way, once more */
            if (!l2x_table(sp, st, v, win, l2x_fxtr))
                j = -1;
            else {
                dsfast_l2x_fx((u8 *)d0, (const u8 *)p3, l2x_xt);
                dsfast_l2x_fx((u8 *)d1, (const u8 *)(p3 + 512), l2x_xt);
            }
        }
        if (j < 0) {
            l2x_why[4]++;
            l2x_other++;
            return 0;
        }
        l2x_nfx++;
        k2_keep(3);
        goto done;
    }
    if (i) {
        l2x_why[i]++;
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
    /* (the ends first: often a column at the edge of the screen has no 3D) */
    if (full == ~0u && (p3[0] & p3[255] & p3[256] & p3[511] & p3[128]) >> 24 == 31 &&
        dsfast_l2x_all((u8 *)d0, (const u8 *)p3) && dsfast_l2x_all((u8 *)d1, (const u8 *)(p3 + 512))) {
        l2x_full++;
        k2_keep(1);
        goto done;
    }
    for (i = 0; i < 32; i += 2) {
        uint8x16_t b = vcombine_u8(vdup_n_u8(set[i]), vdup_n_u8(set[i + 1]));
        vst1q_u8(l2x_m + i * 8, vtstq_u8(b, vld1q_u8(bit8)));
    }
    /* the 2D without the 3D */
    for (i = 0; i < 8; i++)
        w[i] = 0;
    L2X_ENC(v, vis, set);
    L2X_SEL(v, l2x_pl, set, sp + 152 / 4, 0, 0, sp[140 / 4] & ~1u);
    for (j = 0; j < 768; j += 32) {
        vst1q_u8(l2x_pl + j, vqshlq_n_u8(vld1q_u8(l2x_pl + j), 2));
        vst1q_u8(l2x_pl + j + 16, vqshlq_n_u8(vld1q_u8(l2x_pl + j + 16), 2));
    }
    j = k2_y >= 0 ? l2x_second(set, sp[140 / 4] & ~1u, sp[44 / 4]) : -1;
    if (l2x_tr || !dsfast_l2x_mixed((u8 *)d0, (const u8 *)p3, l2x_pl, l2x_m) ||
        !dsfast_l2x_mixed((u8 *)d1, (const u8 *)(p3 + 512), l2x_pl, l2x_m)) {
        if (j < 0)
            j = l2x_second(set, sp[140 / 4] & ~1u, sp[44 / 4]);
        if (!j) {
            l2x_fall++;
            l2x_skip = 3;
            l2x_tr = 0;
            return 0;
        }
        l2x_ntr++;
        i = dsfast_l2x_trans((u8 *)d0, (const u8 *)p3, l2x_pl, l2x_m, l2x_t2);
        i |= dsfast_l2x_trans((u8 *)d1, (const u8 *)(p3 + 512), l2x_pl, l2x_m, l2x_t2);
        l2x_tr = i ? 8 : l2x_tr ? l2x_tr - 1 : 0;
    }
    k2_t2ok = j > 0;
    l2x_mix++;
    k2_keep(2);
done:
    if (cp) {        /* as render_scanline_2d after its loop, without a blend: the picture (1) or its 3D alone (2) */
        u32 o = (sp[92 / 4] * 256 + *(u32 *)(cap + 0x24)) & 0xffff;
        unsigned short *lo = *(unsigned short **)(cap + 0x14) + o, *hi = *(unsigned short **)(cap + 0x18) + 3 * o;
        l2x_ncap++;
        if (l2x_mode == 2) {
            l2x_clo = lo;
            l2x_chi = hi;
            lo = l2x_cref;
            hi = l2x_cref + 256;
        }
        if (cap[0x2d] == 1)
            dsfast_l2x_cap((const u8 *)d0, (const u8 *)d1, lo, hi);
        else {
            L2X_CAP3D(cap, lo, (const u8 *)p3);
            for (i = 0; i < 3; i++)
                L2X_CAP3D(cap, hi + 256 * i, (const u8 *)(p3 + 256 * (i + 1)));
        }
    }
    if (l2x_mode == 2) {
        l2x_ref_on = 1;
        return 0;
    }
    l2x_done0 = (u8 *)d0;
    l2x_done1 = (u8 *)d1;
    return 1 + cp;
}
/* render_scanline_color_convert_direct_32_2x */
static void l2x_convert(u8 *a, u8 *b, u8 *d)
{
    int n = 16;
    if (d == l2x_done0 || d == l2x_done1)
        return;
    do {
        uint8x16x2_t z0 = vzipq_u8(vqshlq_n_u8(vld1q_u8(a + 512), 2), vqshlq_n_u8(vld1q_u8(b + 512), 2));
        uint8x16x2_t z1 = vzipq_u8(vqshlq_n_u8(vld1q_u8(a + 256), 2), vqshlq_n_u8(vld1q_u8(b + 256), 2));
        uint8x16x2_t z2 = vzipq_u8(vqshlq_n_u8(vld1q_u8(a), 2), vqshlq_n_u8(vld1q_u8(b), 2));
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
    if (l2x_clo) {
        u32 d = 0;
        for (i = 0; i < 1024; i++)
            d |= l2x_cref[i] ^ (i < 256 ? l2x_clo[i] : l2x_chi[i - 256]);
        l2x_cbad += d != 0;
        l2x_clo = 0;
    }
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
"   cmp r0, #2\n"
"   movweq r3, #0xbd40\n"          /* after the capture too */
"   movt r3, #0x0804\n"
"   bx r3\n"
);
static void l2x_init(void)
{
    const char *e = getenv("DSFAST_L2X");
    if (getenv("DSFAST_L2T"))
        l2x_trm = 0;
    if (getenv("DSFAST_L2F"))
        l2x_fxm = 0;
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
