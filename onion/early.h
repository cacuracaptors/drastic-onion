/* ------------------------------------------------------------------ 53. the 3D starts right after the lists change hands
   DraStic starts the 3D of a picture at line 215 of the DS, as the DS does, and the game's own work of the vertical blank comes before that: core 1 had
   nothing to do for 2 to 4 ms of each frame, in games where the emulation then waits 7 to 14 ms for the 3D with both cores drawing (Ultimate
   Spider-Man, TrackMania DS). The polygons are final at line 192. What may still change until 215 are the textures (the game takes a bank of video
   memory away, fills it and gives it back) and the registers of the 3D (fog, toon table...). So: start at the end of line 192, and look at 215
   whether one of those changed. If so, or if this picture is to be left out, the 3D is stopped and done again at 215 as always: the picture is the same in
   any case. A game that keeps changing them is left alone for longer and longer stretches.
   TEST: DSFAST_EARLY=0 off, 2 always done again at line 215, 3 the same and compared (with DSFAST_SAME=0) */
#define FN_LINE192_END 0x0808f8d8u             /* gba_backup_auto_save_step: after the input, which may open a menu or load a state */
#define V3D_GEO 0x351170
static int es_mode = 1;
static u32 es_tramp[4] __attribute__((aligned(16)));
static int es_hold, es_level, es_good;
static u8 *es_v;
static u32 es_regs[64];
static s64 es_t;
static u32 *es_look(u32 *o, const u8 *v)       /* the registers that the 3D is drawn with: fog, edges, toon; control, alpha, fog's colour */
{
    static const unsigned short part[4][2] = { { 0x9960, 0x20 }, { 0x99a0, 0x78 }, { 0x9a50, 0x14 }, { 0x9a6c, 0x10 } };
    const u8 *g = v + V3D_GEO;
    u32 i, k;
    for (i = 0; i < 4; i++)
        for (k = 0; k < part[i][1]; k += 4)
            *o++ = *(const u32 *)(g + part[i][0] + k);
    return o;
}
static int es_same(const u8 *v)
{
    u32 now[64], n = (u32)(es_look(now, v) - now), i;
    for (i = 0; i < n; i++)
        if (now[i] != es_regs[i])
            return 0;
    return 1;
}
static void es_stop(void)                      /* what was started is thrown away; afterwards all is as before it */
{
    u8 *v = es_v;
    u8 **shown;
    if (!es_on)
        return;
    shown = (u8 **)(v + 0x103cc0 + 0x249398);
    {
        u8 *was = *shown;
        es_abort = 1;
        wait3d(v + 0x103cc0);
        es_abort = 0;
        *shown = was;
    }
    v[0x35ac07] = 1;                            /* new polygons */
    es_on = 0;
}
/* at line 192 */
static void es_start(void)
{
    u8 *v, *sys = (u8 *)g_sys;
    u32 h;
    if (!es_mode || !sys || es_on || steal_tramp[2] == 0)
        return;
    v = sys + 0x26aff80;
    if (!v[0x35ac07] || (*(u32 *)(v + 0x35abc0) & 0x4000) || !CFG(sys, CFG_THREADED_3D) || CFG(sys, FAST_FORWARD) || alt_cur || alt_pend || pr_pend ||
        hide3d_streak || (*(u32 *)(sys + 0x898dc) & 8))
        return;
    h = pr_hist << 1 | 1;
    if ((h & 0xff) == 0x55 || (h & 0x1ff) == 0x49)
        return;
    if (es_hold) {
        es_hold--;
        return;
    }
    gt_sync();
    es_look(es_regs, v);
    es_v = v;
    es_spoil = es_abort = 0;
    bins_sort();
    pic_new = 1;
    tex_busy = ov_ok;
    ov_now = 0;
    es_t = mono_us();
    es_n++;
    es_on = 1;
    ((void (*)(void *, u32))(void *)hide3d_tramp)(v, 0);
}
static u32 es_sum, es_cmp;
static u32 es_add(const u8 *v)
{
    const u32 *p = *(const u32 **)(v + 0x103cc0 + 0x249394);
    u32 a = 1, b = 0, i;
    for (i = 0; i < 0xc0000 / 4; i++) {
        a = a * 31 + p[i];
        b += a;
    }
    return a ^ b * 7;
}
static void es_check(const u8 *v)
{
    if (es_cmp) {
        es_ncmp++;
        es_ndif += es_add(v) != es_sum;
        es_cmp = 0;
    }
}
/* at line 215: 1 if the picture under way is the right one */
static int es_keep(u8 *v, u32 arg)
{
    volatile u32 *t = (volatile u32 *)(*(u8 **)(v + 0x35ab8c) + 0x4000);
    if (es_mode != 2 && !arg && !es_spoil && v == es_v && !alt_cur && !alt_pend && !pr_pend && t[4] == t[5] && t[6] == t[7] && es_same(v)) {
        if (es_mode == 3) {                     /* (test: done again all the same, and compared in split_finish_rendering) */
            wait3d(v + 0x103cc0);
            es_sum = es_add(v);
            es_cmp = 1;
            es_stop();
            return 0;
        }
        es_on = 0;
        es_gain += (u32)(mono_us() - es_t);
        if (++es_good >= 60)
            es_level = 0;
        return 1;
    }
    es_bad++;
    es_late += arg != 0;
    es_good = 0;
    es_stop();
    if (es_mode != 2) {
        es_hold = 4 << es_level;
        if (es_level < 7)
            es_level++;
    }
    return 0;
}
static void es_line192(u8 *x)
{
    ((void (*)(u8 *))(void *)es_tramp)(x);
    es_start();
}
static void es_setup(void)
{
    const char *e = getenv("DSFAST_EARLY");
    const u32 *f = (const u32 *)FN_LINE192_END;
    if (e)
        es_mode = e[0] - '0';
    if (!es_mode || f[0] != 0xe5903414u || f[1] != 0xe3530000u || f[2] != 0x012fff1eu)
        return;
    es_tramp[0] = f[0];
    es_tramp[1] = f[1];
    es_tramp[2] = 0xe51ff004u;
    es_tramp[3] = FN_LINE192_END + 8;
    mprotect((void *)((u32)es_tramp & ~4095u), 8192, 7);
    flush_icache(es_tramp, es_tramp + 4);
    patch(FN_LINE192_END, (void *)es_line192);
}
