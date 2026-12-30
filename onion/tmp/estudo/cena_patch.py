c=open('dsfast.c').read()
def r(a,b,n=1):
    global c
    assert c.count(a)==n,(c.count(a),a); c=c.replace(a,b)
r("static u32 alt_off_n, alt_late_n, ov_n,","""#define CB 110
static u32 cb_px[CB][5], cb_us[CB][5], cb_n[CB][5], cb_row[CB][5], cb_work[CB], cb_dr[CB], cb_max[CB], cb_i, cb_wait[CB], cb_3d[CB], cb_all;
static u32 pf_wait3d;
static u32 alt_off_n, alt_late_n, ov_n,""")
r("    frame_sync(sys, work_us);\n    alt_follow(sys);\n","""    {
        static u32 fr, fd = 1;
        if (fd) { cb_dr[cb_i]++; cb_work[cb_i] += (u32)work_us; if (work_us > cb_max[cb_i] && work_us < 150000) cb_max[cb_i] = (u32)work_us; cb_wait[cb_i] += pf_wait3d; }
        cb_3d[cb_i] += cb_all; cb_all = 0;
        fd = !F(sys, SKIP_NEXT);
        if (++fr % 60 == 0 && cb_i < CB - 1) cb_i++;
    }
    frame_sync(sys, work_us);
    alt_follow(sys);
""")
c=c.replace("    __sync_fetch_and_add(&pf_3d, (u32)(mono_us() - t));","    t = mono_us() - t;\n    __sync_fetch_and_add(&pf_3d, (u32)t); __sync_fetch_and_add(&cb_all, (u32)t);")
r("""    if (f3d_mode == 3 && height && ((*(u32 *)(poly + 4) >> 4) & 3) != 3) {
        if (f3d_whole(rt, edge, poly, scan, height, flags, a8, 0))
            return;
    }
    ((void (*)(u8 *, u8 *, u8 *, u8 *, u32, u32, u32, u32))(void *)su4_tramp)(rt, edge, poly, buf, scan, height, flags, a8);
""","""    u32 pa = (*(u32 *)(poly + 4) >> 16) & 31, kd = (*(u32 *)(poly + 4) >> 4) & 3, k = kd == 3 ? 4 : !(flags & 1) ? 0 : pa == 31 || !pa ? 1 : 2, b = cb_i, q, px = 0;
    s64 t = mono_us();
    if (!(f3d_mode == 3 && height && kd != 3 && f3d_whole(rt, edge, poly, scan, height, flags, a8, 0))) {
        if (k < 3) k = 3;
        ((void (*)(u8 *, u8 *, u8 *, u8 *, u32, u32, u32, u32))(void *)su4_tramp)(rt, edge, poly, buf, scan, height, flags, a8);
    }
    t = mono_us() - t;
    for (q = 0; q < height; q++) px += *(unsigned short *)(edge + 1584 + q * 4);
    __sync_fetch_and_add(&cb_px[b][k], px); __sync_fetch_and_add(&cb_us[b][k], (u32)t); __sync_fetch_and_add(&cb_n[b][k], 1); __sync_fetch_and_add(&cb_row[b][k], height);
""")
b='    log_printf(f, "automatic frameskip: mode'
r(b,"""    { u32 i, k; for (i = 0; i < cb_i; i++) if (cb_dr[i]) {
        u32 d = cb_dr[i];
        log_printf(f, "CENA %u %u %u %u %u %u", i, d, cb_work[i] / d / 100, cb_max[i] / 100, cb_wait[i] / d / 100, cb_3d[i] / d / 100);
        for (k = 0; k < 5; k++) log_printf(f, " | %u %u %u %u", cb_px[i][k] / d / 1000, cb_us[i][k] / d / 100, cb_n[i][k] / d, cb_row[i][k] / d);
        log_printf(f, "\\n");
    } }
"""+b)
open('dsfast.c','w').write(c)
