/* ------------------------------------------------------------------ 22. the 2D over the 3D, kept while it does not change
   The 2D layers drawn with the 3D (score, lap, health...) are the same frame after frame (GTA Chinatown Wars: 99.6% of
   the frames, Mario Kart DS: 67%), and DraStic fetches, sorts and puts them together again for every line. Here, with the
   high-res lines of 20., once per frame everything they come from is summed up: the engine's registers, its palettes, its
   sprites, and the maps and tiles they use. While that stays the same, each line is made from the 2D kept ready and the
   3D of the frame, and render_scanline is not called. Only whole frames without register changes on the way, with plain
   tiled backgrounds and plain sprites; the lines 20. leaves to DraStic stay with DraStic.
   What render_scanline changes in the engine while it goes down the screen is kept too, line by line, and put back
   before a line DraStic has to draw and at the end.
   DSFAST_K2D=0 off, 2 = DraStic draws everything, the kept lines are compared. */
#define FN_RENDER_LINES 0x0804f480u     /* video_2d_render_scanlines(engine, first, last, capture) */
#define FN_LINE_3D      0x080790a8u     /* render_scanline_3d(video, line) */
#define FN_TILED        0x080bcb4cu
static u32 k2_tramp[4] __attribute__((aligned(16)));
typedef struct { u32 w[8]; } k2_sum;
typedef struct { u8 r[116]; u32 x[4]; } k2_state;           /* +0x24..+0x97, and where BG2 and BG3 are */
static u8 k2_pl[192][1024] __attribute__((aligned(64)));    /* 2D of the line (l2x_pl) and where the 3D shows (l2x_m) */
static u8 k2_kind[192];                                     /* 1 the 3D covers it all, 2 mixed, 3 with blending */
static k2_state k2_st[193];
static k2_sum k2_last, k2_rec, k2_map[4];
static u32 k2_hi[4], k2_have, k2_bytes, k2_ref[1024] __attribute__((aligned(16)));
static int k2_on;                                           /* 0 as always, 1 keeping, 2 using what is kept */

static void k2_add(k2_sum *s, const void *mem, u32 bytes)
{
    const u32 *p = (const u32 *)((u32)mem & ~3u);
    uint32x4_t a = vld1q_u32(s->w), b = vld1q_u32(s->w + 4);
    k2_bytes += bytes;
    for (; bytes >= 64; bytes -= 64, p += 16) {
        __asm__ volatile("pld [%0, #192]" :: "r"(p));
        a = vaddq_u32(a, vld1q_u32(p));      b = vaddq_u32(b, a);
        a = vaddq_u32(a, vld1q_u32(p + 4));  b = vaddq_u32(b, a);
        a = vaddq_u32(a, vld1q_u32(p + 8));  b = vaddq_u32(b, a);
        a = vaddq_u32(a, vld1q_u32(p + 12)); b = vaddq_u32(b, a);
        b = vsriq_n_u32(vshlq_n_u32(b, 5), b, 27);
    }
    for (; bytes >= 4; bytes -= 4, p++) {
        a = vaddq_u32(a, vld1q_dup_u32(p));
        b = vaddq_u32(b, a);
        b = vsriq_n_u32(vshlq_n_u32(b, 5), b, 27);
    }
    vst1q_u32(s->w, a);
    vst1q_u32(s->w + 4, b);
}
static int k2_same(const k2_sum *a, const k2_sum *b)
{
    int i;
    for (i = 0; i < 8; i++)
        if (a->w[i] != b->w[i])
            return 0;
    return 1;
}
static void k2_save(const u8 *v, k2_state *s)
{
    __builtin_memcpy(s->r, v + 0x24, 116);
    s->x[0] = *(u32 *)(v + 0x228); s->x[1] = *(u32 *)(v + 0x22c);
    s->x[2] = *(u32 *)(v + 0x2b8); s->x[3] = *(u32 *)(v + 0x2bc);
}
static void k2_back(u8 *v, const k2_state *s)
{
    __builtin_memcpy(v + 0x24, s->r, 116);
    *(u32 *)(v + 0x228) = s->x[0]; *(u32 *)(v + 0x22c) = s->x[1];
    *(u32 *)(v + 0x2b8) = s->x[2]; *(u32 *)(v + 0x2bc) = s->x[3];
}
/* everything the 2D comes from; 0 = not a case for this */
static int k2_key(u8 *v, k2_sum *s)
{
    static const u8 szb[4][4] = { { 1, 4, 16, 64 }, { 2, 4, 8, 32 }, { 2, 4, 8, 32 }, { 0, 0, 0, 0 } };   /* tiles */
    static const u8 szw[4][4] = { { 1, 2, 4, 8 }, { 2, 4, 4, 8 }, { 1, 1, 2, 4 }, { 0, 0, 0, 0 } }, szh[4][4] = { { 1, 2, 4, 8 }, { 1, 1, 2, 4 }, { 2, 4, 4, 8 }, { 0, 0, 0, 0 } };
    u8 *video = *(u8 **)v, *mem = *(u8 **)video, *cfg = *(u8 **)(video + 4);
    u32 dc = *(u32 *)(v + 0x70), bg = *(u32 *)(mem + 0xfc814), obj = bg + (8u << 19), i, lo = ~0u, hi = 0;
    __builtin_memset(s, 0, sizeof *s);
    k2_add(s, v + 0x0c, 16);
    k2_add(s, v + 0x24, 0x2d8 - 0x24);
    k2_add(s, v + 0x20f50, 0x20);
    k2_add(s, cfg + 0x49c, 8);
    k2_add(s, *(void **)(v + 0x0c), 1024);
    if ((dc >> 16 & 3) != 1 || !(dc & 8))
        return k2_no(1);
    for (i = 1; i < 4; i++)
        if (dc >> (8 + i) & 1) {
            const u8 *l = v + 0x98 + 0x90 * i;
            u32 c = *(unsigned short *)(l + 0x78), mb, tb, ms, tsz = c & 0x80 ? 64 : 32, k, m;
            k2_sum t;
            if (*(u32 *)(l + 0x18) != FN_TILED || *(u32 *)(l + 0x10))
                return k2_no(2);
            mb = bg + ((dc >> 27 & 7) << 16) + ((c >> 8 & 31) << 11);
            tb = bg + ((dc >> 24 & 7) << 16) + ((c >> 2 & 15) << 14);
            ms = 2048u << ((c >> 14 & 1) + (c >> 15 & 1));
            __builtin_memset(&t, 0, sizeof t);
            k2_add(&t, (void *)mb, ms);
            if (!k2_same(&t, &k2_map[i]) || !k2_hi[i]) {
                const unsigned short *p = (const unsigned short *)mb;
                for (k = m = 0; k < ms / 2; k++)
                    if ((p[k] & 1023u) > m)
                        m = p[k] & 1023u;
                k2_map[i] = t;
                k2_hi[i] = m + 1;
            }
            k2_add(s, &t, sizeof t);
            k2_add(s, (void *)tb, k2_hi[i] * tsz);
            if (l[0x8d] && *(u32 *)(l + 0x0c))
                k2_add(s, *(void **)(l + 0x0c), 8192);
        }
    if (dc & 0x1000) {
        const unsigned short *o = *(const unsigned short **)(v + 0x18);
        u32 step = dc & 16 ? 32u << (dc >> 20 & 3) : 32, a, e;
        k2_add(s, o, 1024);
        for (i = 0; i < 128; i++, o += 4) {
            u32 a0 = o[0], a1 = o[1], a2 = o[2], sh = a0 >> 14, sz = a1 >> 14, big = a0 >> 13 & 1;
            if ((a0 & 0x300) == 0x200)
                continue;                /* off */
            if ((a0 & 0x100) || (a0 >> 10 & 3) == 3 || sh == 3)
                return k2_no(3);         /* turned or bitmap sprite */
            a = (a2 & 1023) * step;
            e = a + (dc & 16 ? (u32)szb[sh][sz] << (5 + big) : ((u32)szh[sh][sz] - 1) * 1024 + ((u32)szw[sh][sz] << (5 + big)));
            if (a < lo)
                lo = a;
            if (e > hi)
                hi = e;
        }
        if (hi > lo) {
            if (hi - lo > 0x20000)
                return k2_no(4);
            k2_add(s, (void *)(obj + lo), hi - lo);
        }
        if ((dc >> 31) && *(u32 *)(v + 0x14))
            k2_add(s, *(void **)(v + 0x14), 8192);
    }
    return 1;
}
static u8 k2_ftr[192];
static u8 k2_fx[192][2560] __attribute__((aligned(16)));     /* l2x_xt of the line (kind 3) */
/* the end of dsfast_l2x_line: this line can be kept */
/* k2_free: the 16-column groups of the line with no 2D over the 3D; k2_gap: frames to wait after one of them had no 3D */
static unsigned short k2_free[192];
static u8 k2_gap[192];
static u8 k2_t2[192][256] __attribute__((aligned(16))), k2_tr[192];     /* l2x_t2 of the line; k2_tr: 128 = there is none, else frames to draw it as translucent */
static int k2_runs = 1;
static u32 k2_nfree, k2_nline, k2_ngap;
HIDDEN extern int dsfast_l2x_runs(u8 *d, const u8 *a, const u8 *t, const u8 *m, u32 g);
static void k2_keep(int kind)
{
    if (k2_y < 0)
        return;
    if (kind == 3) {
        __builtin_memcpy(k2_fx[k2_y], l2x_xt, sizeof l2x_xt);
        k2_kind[k2_y] = 3;
        k2_ftr[k2_y] = (u8)l2x_xtr;
        return;
    }
    if (kind == 2) {
        __builtin_memcpy(k2_pl[k2_y], l2x_pl, 768);
        __builtin_memcpy(k2_pl[k2_y] + 768, l2x_m, 256);
        k2_kind[k2_y] = 2;
        {
            u32 i, g = 0;
            for (i = 0; i < 16; i++) {
                const u32 *m = (const u32 *)(l2x_m + 16 * i);
                g |= (u32)((m[0] & m[1] & m[2] & m[3]) == ~0u) << i;
            }
            k2_free[k2_y] = (unsigned short)g;
            k2_gap[k2_y] = 0;
            k2_tr[k2_y] = k2_t2ok ? 0 : 128;
            if (k2_t2ok)
                __builtin_memcpy(k2_t2[k2_y], l2x_t2, 256);
        }
    } else if (!k2_kind[k2_y])
        k2_kind[k2_y] = 1;
}
/* a line from what is kept; 0 = DraStic has to draw it */
static int k2_line(u8 *v, u8 *d0, u8 *d1, u32 y)
{
    const u8 *p3, *t = k2_pl[y];
    u32 i;
    if (!k2_kind[y] || l2x_skip)
        return 0;
    p3 = ((const u8 *(*)(void *, u32))FN_LINE_3D)(*(void **)v, y);
    if (!p3)
        return 0;
    if (k2_kind[y] == 3) {
        i = (u32)dsfast_l2x_fx(d0, p3, k2_fx[y]);
        i |= (u32)dsfast_l2x_fx(d1, p3 + 2048, k2_fx[y]) << 2;
        return i == (k2_ftr[y] ? 15u : 0u);      /* else DraStic (and the line is kept again) */
    }
    if (k2_kind[y] == 1)
        return dsfast_l2x_all(d0, p3) && dsfast_l2x_all(d1, p3 + 2048);
    if (y < 191)
        for (i = 0; i < 1024; i += 64)
            __asm__ volatile("pld [%0]" :: "r"(t + 1024 + i));
    if (k2_tr[y] && k2_tr[y] < 128)
        goto trans;
    if (k2_runs && k2_free[y]) {
        u32 g = k2_free[y];
        if (k2_gap[y])
            k2_gap[y]--;
        else {
            k2_nline++;
            k2_nfree += (u32)__builtin_popcount(g);
            if (dsfast_l2x_runs(d0, p3, t, t + 768, g) && dsfast_l2x_runs(d1, p3 + 2048, t, t + 768, g))
                return 1;
            k2_gap[y] = 30;
            k2_ngap++;
        }
    }
    if (dsfast_l2x_mixed(d0, p3, t, t + 768) && dsfast_l2x_mixed(d1, p3 + 2048, t, t + 768))
        return 1;
    if (k2_tr[y] == 128) {
        l2x_skip = 3;
        return 0;
    }
trans:
    l2x_ntr++;
    i = (u32)dsfast_l2x_trans(d0, p3, t, t + 768, k2_t2[y]);
    i |= (u32)dsfast_l2x_trans(d1, p3 + 2048, t, t + 768, k2_t2[y]);
    k2_tr[y] = i ? 8 : k2_tr[y] ? k2_tr[y] - 1 : 0;
    return 1;
}
/* called by hide_render_scanline (engine A, k2_on): 1 = the line is done */
static int k2_scanline(u8 *v, u8 *dst, u32 y)
{
    u32 pitch = (*(u32 *)(v + 32) >> 3) * 4;
    if (k2_on == 1)
        k2_save(v, &k2_st[y]);
    else if (k2_mode == 1) {
        if (k2_line(v, dst, dst + pitch, y)) {
            k2_used++;
            return 1;
        }
        k2_back(v, &k2_st[y]);
        k2_left++;
    } else {
        k2_state now;
        u32 i, d = 0;
        k2_save(v, &now);
        for (i = 0; i < sizeof now / 4; i++)
            d |= ((u32 *)&now)[i] ^ ((u32 *)&k2_st[y])[i];
        k2_badst += d != 0;
        k2_chk = k2_line(v, (u8 *)k2_ref, (u8 *)(k2_ref + 512), y);
        l2x_skip = 0;
    }
    k2_y = (int)y;
    return 0;
}
static void k2_after(u8 *v, const u8 *dst)
{
    u32 pitch = (*(u32 *)(v + 32) >> 3) * 4, i, d = 0;
    k2_y = -1;
    if (!k2_chk)
        return;
    k2_chk = 0;
    for (i = 0; i < 512; i++)
        d |= (((u32 *)dst)[i] ^ k2_ref[i]) | (((u32 *)(dst + pitch))[i] ^ k2_ref[512 + i]);
    k2_cmp++;
    k2_bad += d != 0;
}
static void k2_lines(u8 *v, u32 first, u32 last, u8 *cap)
{
    u8 *video = *(u8 **)v, *mem;
    k2_sum s;
    int h = hidden_screen();
    if (v[0x97]) {
        /* Engine B: straight to DraStic. With both screens in sight (while MENU is down) it is drawn on the other thread at the
           same time as A, and what is below belongs to A: once B took k2_on for its own at its end, got A's registers, passed
           for A from then on and waited for the 3D as well; one signal wakes one waiter, and the emulation stopped */
        ((void (*)(u8 *, u32, u32, u8 *))(void *)k2_tramp)(v, first, last, cap);
        return;
    }
    early3d();
    k2_on = 0;
    if (l2x_mode == 1 && *(u32 *)(v + 0x1c) &&
        !(h >= 0 && *(void **)(v + 0x1c) == *(void **)(DS_SCREENS + 28 * h + 4))) {
        s32 *dma = (s32 *)(*(u8 **)video + 0xfc000);
        mem = *(u8 **)(video + 4);
        k2_frames++;
        if (first || last != 191 || *(u32 *)(v + 0x80f68) != *(u32 *)(v + 0x80f6c))
            k2_no(5);
        else if (!(*(u32 *)(mem + 0x49c) & 1) || (cap && cap[0x2d]) || (dma[0x658 / 4] | dma[0x678 / 4] | dma[0x698 / 4] | dma[0x6b8 / 4]) < 0 ||
                 ((int (*)(void))0x080a8a00u)() != 4)
            k2_no(6);
        else if (k2_key(v, &s)) {
            if (k2_have && k2_same(&s, &k2_rec))
                k2_on = 2;
            else if (k2_same(&s, &k2_last)) {
                k2_on = 1;
                k2_have = 0;
                k2_kept++;
                __builtin_memset(k2_kind, 0, sizeof k2_kind);
            } else
                k2_new++;
            k2_last = s;
        }
    }
    k2_tot += k2_bytes >> 10;
    k2_bytes = 0;
    if (*(u32 *)(v + 0x1c)) {
        if (k2_on == 2 && rep_mode && (pr_hist == 0x55555555u || pr_hist == 0xaaaaaaaau) && k2_mode == 1 && h >= 0 && pic_shown && pic_last == pic_seq && !CFG(g_sys, FAST_FORWARD)) {
            /* the picture on the screen is this one: the lines' events only, as in a frame left out */
            void *dst = *(void **)(v + 0x1c);
            k2_on = 0;
            *(void **)(v + 0x1c) = 0;
            ((void (*)(u8 *, u32, u32, u8 *))(void *)k2_tramp)(v, first, last, cap);
            if (!*(void **)(v + 0x1c))
                *(void **)(v + 0x1c) = dst;
            k2_back(v, &k2_st[192]);
            F(g_sys, SKIP_NEXT) = 1;
            rep_set = 1;
            rep_n++;
            return;
        }
        pic_shown = k2_on != 0 && h >= 0;
        pic_last = pic_seq;
        pic_drawn = sync_count;
    }
    ((void (*)(u8 *, u32, u32, u8 *))(void *)k2_tramp)(v, first, last, cap);
    late3d();
    if (k2_on == 1) {
        k2_save(v, &k2_st[192]);
        k2_rec = s;
        k2_have = 1;
    } else if (k2_on == 2 && k2_mode == 1)
        k2_back(v, &k2_st[192]);
    if (k2_on)
        k2_on = 0;
}
static void k2_init(void)
{
    const char *e = getenv("DSFAST_K2D");
    if (getenv("DSFAST_K2R"))      /* TEST */
        k2_runs = 0;
    if (e)
        k2_mode = e[0] - '0';
    if (!k2_mode)
        return;
    if (!l2x_mode || *(u32 *)FN_RENDER_LINES != 0xe16d42f4u || *(u32 *)(FN_RENDER_LINES + 4) != 0xe1cd60f8u ||
        *(u32 *)FN_LINE_3D != 0xe5903004u) {
        k2_mode = 0;
        return;
    }
    k2_tramp[0] = *(u32 *)FN_RENDER_LINES;
    k2_tramp[1] = *(u32 *)(FN_RENDER_LINES + 4);
    k2_tramp[2] = 0xe51ff004;
    k2_tramp[3] = FN_RENDER_LINES + 8;
    mprotect((void *)((u32)k2_tramp & ~4095u), 8192, 7);
    flush_icache(k2_tramp, k2_tramp + 4);
    patch(FN_RENDER_LINES, (void *)k2_lines);
}
