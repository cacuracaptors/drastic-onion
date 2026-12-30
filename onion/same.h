/* ------------------------------------------------------------------ 29. the parts of the 3D that are the same as before
   Many games send the same polygons again for each picture (menus, a map, a room where nothing moves, 2D games made of polygons),
   and DraStic draws them all again. Here, for each bin (32 lines), everything its picture comes from is summed up: its
   polygons in their order, their vertices, their textures and the 3D registers. DraStic's pictures take turns in 2 or 3 buffers: if
   this buffer already has that picture of the bin nothing is done, if another one has it, it is copied, else it is drawn.
   A texture changes only when DraStic converts it again, new or in its place (texture_cache_create); games load the same ones again and
   again (Contra 4: 30 per frame), so what stands for it is the sum of its converted contents, made once after each conversion. Not used with edge marking (a bin's edges depend on the next one) nor with a
   picture as the background. Where nothing comes back in 4 pictures the next 28 are
   drawn without looking, and then 56, 112, 224: the look costs 0.4 ms per picture.
   DSFAST_SAME=0 off, 2 = everything is drawn, and compared. */
struct sm_buf { u8 *buf; u32 ep, ok, at; k2_sum h[12]; };
static struct sm_buf sm_b[3];
static volatile u32 sm_ep = 1;
static volatile int sm_lock;
static int sm_mode = 1;
static u32 sm_keep, sm_copy, sm_draw, sm_bad, sm_words, sm_cost, sm_turn, sm_seen, sm_hit, sm_sleep, sm_long, sm_made;
static struct { u32 h[4], src[4], p, n, ok, x; } sm_ser[1024] __attribute__((aligned(16)));     /* converted textures: address -> sum (n: made) */
static u32 sm_used;
static void sm_drop(void) { __sync_fetch_and_add(&sm_ep, 1); }
static const u32 *sm_tex(u32 p)
{
    static const u8 texel[8] = { 0, 1, 1, 1, 1, 4, 1, 4 };
    static const unsigned short colours[8] = { 0, 1024, 16, 64, 1024, 0, 1024, 0 };      /* bytes of the converted palette */
    u32 i = p >> 4 & 1023;
    while (sm_ser[i].p && sm_ser[i].p != p)
        i = (i + 1) & 1023;
    if (!sm_ser[i].p)
        return 0;
    if (!sm_ser[i].n) {
        const u8 *tc = (const u8 *)p;
        u32 f = tc[0x2d] & 7;
        k2_sum t;
        __builtin_memset(&t, 0, sizeof t);
        k2_add(&t, *(void *const *)(tc + 0xc), (u32)*(const unsigned short *)(tc + 0x24) * *(const unsigned short *)(tc + 0x26) * texel[f]);
        if (tc[0x2e] && *(void *const *)(tc + 0x10))
            k2_add(&t, *(void *const *)(tc + 0x10), colours[f]);
        vst1q_u32(sm_ser[i].h, vaddq_u32(vsriq_n_u32(vshlq_n_u32(vld1q_u32(t.w), 11), vld1q_u32(t.w), 21), vld1q_u32(t.w + 4)));
        __sync_synchronize();
        sm_ser[i].n = 1;
    }
    return sm_ser[i].h;
}
static void dsfast_tex_made(u32 p)            /* the 3D thread, before it hands out the bins */
{
    u32 i = p >> 4 & 1023;
    if (!p)
        return;
    if (sm_used > 768) {
        __builtin_memset(sm_ser, 0, sizeof sm_ser);
        sm_used = 0;
        sm_drop();
    }
    while (sm_ser[i].p && sm_ser[i].p != p)
        i = (i + 1) & 1023;
    if (!sm_ser[i].p) {
        sm_ser[i].p = p;
        sm_used++;
    }
    sm_ser[i].n = 0;
    sm_made++;
}
/* A bank of video memory given to the game and back makes every texture in it be converted again, though most were not
   written to. Here what a texture comes from (its data and its colours in video memory) is summed up first, and it is left as it is
   when nothing changed. DSFAST_TEXKEEP=0 off, 2 = converted all the same, and compared. */
static u32 sm_tramp[4] __attribute__((aligned(16)));
static int tk_mode = 1;
static u32 tk_kept, tk_conv, tk_new, tk_other, tk_bad, tk_sum_us, tk_conv_us, tk_kb, tk_fmt[8];
static int tk_source(k2_sum *s, const u8 *cache, u32 params, u32 pal)
{
    static const u8 bits[8] = { 0, 1, 3, 2, 1, 3, 1, 0 };
    static const unsigned short colours[8] = { 0, 32, 4, 16, 256, 0, 8, 0 };
    u32 f = params >> 26 & 7, at = (params & 0xffff) << 3, slot = at >> 17, n, left;
    const u8 *v = *(const u8 *const *)cache, *const *tex = (const u8 *const *)(v + 0x1108), *const *co = (const u8 *const *)(v + 0x1118);
    if (!f || f == 5)
        return 0;
    __builtin_memset(s, 0, sizeof *s);
    n = (128u << (params >> 20 & 7) << (params >> 23 & 7)) >> bits[f];
    at &= 0x1ffff;
    left = 0x20000 - at;
    if (!tex[slot] || (n > left && !tex[(slot + 1) & 3]) || (n > left && n - left > 0x20000))
        return 0;
    k2_add(s, tex[slot] + at, n < left ? n : left);
    if (n > left)
        k2_add(s, tex[(slot + 1) & 3], n - left);
    tk_kb += n >> 10;
    if (colours[f]) {
        pal <<= f == 2 ? 2 : 3;                              /* in colours */
        slot = pal >> 13;
        pal &= 0x1fff;
        if (slot > 5 || pal + colours[f] > 0x2000 || !co[slot])
            return 0;
        k2_add(s, co[slot] + pal * 2, colours[f] * 2);
    }
    return 1;
}
static void sm_create(u32 el, u32 cache, u32 params, u32 pal)  /* texture_cache_create: a new one, or the same one converted again */
{
    u32 t = thread_us(), i = el >> 4 & 1023, h[4], old[4], had = 0;
    k2_sum s;
    int again = *(u32 *)(el + 12) != 0, known;
    tk_fmt[params >> 26 & 7]++;
    known = tk_mode && tk_source(&s, (const u8 *)cache, params, pal);
    if (known)
        vst1q_u32(h, vaddq_u32(vsriq_n_u32(vshlq_n_u32(vld1q_u32(s.w), 11), vld1q_u32(s.w), 21), vld1q_u32(s.w + 4)));
    while (sm_ser[i].p && sm_ser[i].p != el)
        i = (i + 1) & 1023;
    if (known && again && sm_ser[i].p == el && sm_ser[i].ok && *(u32 *)el == (params & 0xfff0ffff) && *(unsigned short *)(el + 42) == pal &&
        !((sm_ser[i].src[0] ^ h[0]) | (sm_ser[i].src[1] ^ h[1]) | (sm_ser[i].src[2] ^ h[2]) | (sm_ser[i].src[3] ^ h[3]))) {
        tk_kept++;
        if (tk_mode == 1) {
            *(u8 *)(el + 44) = 0;
            tk_sum_us += thread_us() - t;
            return;
        }
        if (sm_tex(el)) {
            __builtin_memcpy(old, sm_ser[i].h, 16);
            had = 1;
        }
    } else if (!again)
        tk_new++;
    else if (known)
        tk_conv++;
    else
        tk_other++;
    tk_sum_us += thread_us() - t;
    t = thread_us();
    ((void (*)(u32, u32, u32, u32))(void *)sm_tramp)(el, cache, params, pal);
    tk_conv_us += thread_us() - t;
    dsfast_tex_made(el);
    for (i = el >> 4 & 1023; sm_ser[i].p && sm_ser[i].p != el; i = (i + 1) & 1023)
        ;
    sm_ser[i].ok = known;
    if (known)
        __builtin_memcpy(sm_ser[i].src, h, 16);
    if (had && sm_tex(el) && ((old[0] ^ sm_ser[i].h[0]) | (old[1] ^ sm_ser[i].h[1]) | (old[2] ^ sm_ser[i].h[2]) | (old[3] ^ sm_ser[i].h[3])))
        tk_bad++;
}
static void sm_list(k2_sum *s, const u8 *v, const u8 *g, u32 sel, u32 bin, int alpha)
{
    const unsigned short *l = (const unsigned short *)(v + (alpha ? 0x28fcf0 : 0x283cc0) + bin * 0x1004);
    u32 n = *(const u32 *)((const u8 *)l + 0x1000), i;
    const u8 *verts = g + sel * 0x18004 + 0x9a9c, *base = g + sel * 0xa004 + (alpha ? 0x4daac : 0x39aa4);
    uint32x4_t a = vld1q_u32(s->w), b = vld1q_u32(s->w + 4);
    a = vaddq_u32(a, vdupq_n_u32(n + 1));
    for (i = 0; i < n && i < 2048; i++) {
        const u8 *p = base + (u32)l[i] * 20, *q = verts + (u32)*(const unsigned short *)(p + 18) * 16;
        u32 k = *(const u32 *)(p + 8) & 15, t = *(const u32 *)(p + 12);
        a = vaddq_u32(a, vsetq_lane_u32(0, vld1q_u32((const u32 *)p), 3));
        b = vaddq_u32(vsriq_n_u32(vshlq_n_u32(b, 5), b, 27), a);
        a = vaddq_u32(a, vdupq_n_u32(*(const unsigned short *)(p + 16)));
        if (t) {
            const u32 *x = sm_tex(t);                        /* (none: from before this was at work) */
            a = vaddq_u32(a, x ? vld1q_u32(x) : vdupq_n_u32(t));
        }
        b = vaddq_u32(vsriq_n_u32(vshlq_n_u32(b, 5), b, 27), a);
        for (; k; k--, q += 16) {
            a = vaddq_u32(a, vld1q_u32((const u32 *)q));
            b = vaddq_u32(vsriq_n_u32(vshlq_n_u32(b, 5), b, 27), a);
        }
    }
    vst1q_u32(s->w, a);
    vst1q_u32(s->w + 4, b);
}
static void sm_put(u8 *d, const u8 *s)                       /* 64 KB */
{
    int n = 0x10000 / 64;
    do {
        uint8x16x4_t q;
        __asm__ volatile("pld [%0, #256]" :: "r"(s));
        q.val[0] = vld1q_u8(s); q.val[1] = vld1q_u8(s + 16); q.val[2] = vld1q_u8(s + 32); q.val[3] = vld1q_u8(s + 48);
        vst1q_u8(d, q.val[0]); vst1q_u8(d + 16, q.val[1]); vst1q_u8(d + 32, q.val[2]); vst1q_u8(d + 48, q.val[3]);
        s += 64;
        d += 64;
    } while (--n);
}
static void sm_bin(u8 *rt, u32 bin, void (*draw)(u8 *, u32, void (*)(u8 *), int), void (*orig)(u8 *))
{
    u8 *v = *(u8 **)(rt + 0x24000), *g = *(u8 **)(rt + 0x24004), *r = v + 0x34d000, *buf = *(u8 **)(r + 0x54), *d = buf + (bin << 16);
    u32 ep = sm_ep, dc = *(u32 *)(r + 0x40), bit = 1u << bin, i, c;
    struct sm_buf *s = 0, *o = 0;
    k2_sum h;
    const u8 *from = 0;
    u8 *want = 0;
    while (__sync_lock_test_and_set(&sm_lock, 1))
        ;
    for (i = 0; i < 3; i++)
        if (sm_b[i].buf == buf)
            s = &sm_b[i];
    if (!s) {
        s = &sm_b[sm_turn++ % 3];
        s->buf = buf;
        s->ok = 0;
    }
    if (s->ep != ep) {
        s->ep = ep;
        s->ok = 0;
    }
    c = sm_sleep;
    if (c)
        sm_sleep--;
    else if (++sm_seen >= 12 * 4) {          /* 4 pictures (the first only fills the sums): worth it? */
        if (sm_hit >= 6)
            sm_long = 0;
        else {
            sm_long = !sm_long ? 28 : sm_long < 224 ? sm_long * 2 : 224;
            sm_sleep = 12 * sm_long;
        }
        sm_seen = sm_hit = 0;
    }
    __sync_lock_release(&sm_lock);
    if (c || (dc & 0x4000) || ((dc & 0x20) && !rt[0x240ac])) {
        __sync_fetch_and_and(&s->ok, ~bit);
        draw(rt, bin, orig, 0);
        return;
    }
    c = thread_us();
    __builtin_memset(&h, 0, sizeof h);
    k2_add(&h, r + 0x40, 0x14);
    k2_add(&h, g + 0x9960, 0xe0);            /* fog density, edge and toon colours */
    k2_add(&h, g + 0x9a60, 0x20);            /* fog colour and offset */
    sm_list(&h, v, g, g[0x9a88] ^ 1u, bin, 0);
    sm_list(&h, v, g, g[0x9a88] ^ 1u, bin, 1);
    if ((s->ok & bit) && k2_same(&h, &s->h[bin]))
        from = d;
    else
        for (i = 0; i < 3 && !from; i++) {
            o = &sm_b[i];
            if (o != s && o->buf && o->ep == ep && (o->ok & bit) && k2_same(&h, &o->h[bin]))
                from = o->buf + (bin << 16);
        }
    if (from) {
        __sync_fetch_and_add(&sm_hit, 1);
        __sync_fetch_and_add(from == d ? &sm_keep : &sm_copy, 1);
        if (sm_mode == 2) {
            want = (u8 *)malloc(0x10000);
            if (want)
                memcpy(want, from, 0x10000);
        } else {
            if (from != d) {
                __sync_fetch_and_and(&s->ok, ~bit);
                sm_put(d, from);
                s->h[bin] = h;
                __sync_fetch_and_or(&s->ok, bit);
            }
            __sync_fetch_and_add(&sm_cost, thread_us() - c);
            return;
        }
    }
    __sync_fetch_and_add(&sm_cost, thread_us() - c);
    __sync_fetch_and_add(&sm_draw, 1);
    __sync_fetch_and_and(&s->ok, ~bit);
    draw(rt, bin, orig, 0);
    s->h[bin] = h;
    __sync_fetch_and_or(&s->ok, bit);
    if (want) {
        u32 n = 0;
        for (i = 0; i < 0x4000; i++)
            n += ((u32 *)want)[i] != ((u32 *)d)[i];
        if (n) {
            __sync_fetch_and_add(&sm_bad, 1);
            __sync_fetch_and_add(&sm_words, n);
        }
        free(want);
    }
}
static void sm_write(void *f)
{
    log_printf(f, "textures asked to be converted: mode %d, the same as before %u, changed %u, new %u, not looked at %u; looking %u us (%u KB), converting %u us; kinds %u %u %u %u %u %u %u; different %u\n",
               tk_mode, tk_kept, tk_conv, tk_new, tk_other, tk_sum_us, tk_kb, tk_conv_us, tk_fmt[1], tk_fmt[2], tk_fmt[3], tk_fmt[4], tk_fmt[5], tk_fmt[6], tk_fmt[7], tk_bad);
    if (sm_keep | sm_copy | sm_draw)
        log_printf(f, "3D bins the same as before: mode %d, left as they were %u, copied %u, drawn %u; %u us to look at them; textures made %u; different %u (%u words)\n",
                   sm_mode, sm_keep, sm_copy, sm_draw, sm_cost, sm_made, sm_bad, sm_words);
}
static void sm_setup(void)
{
    const char *e = getenv("DSFAST_SAME");
    if (e)
        sm_mode = e[0] - '0';
    e = getenv("DSFAST_TEXKEEP");
    if (e)
        tk_mode = e[0] - '0';
    if (*(u32 *)0x0808c900u != 0xe16d42f4u || *(u32 *)0x0808c904u != 0xe6ff5072u)
        sm_mode = 0;
    if (sm_mode)
        ov_hook(sm_tramp, 0x0808c900u, (void *)sm_create);
}
