/* ------------------------------------------------------------------ 26. geometry on the other core
   The game's 3D commands go to a queue; DraStic works through it (matrices, lights, clipping: process_geometry) on the
   emulation thread, 1024 commands at a time or when the game reads a result: 3 of the 14 ms of a frame in Spirit Tracks.
   Here the game fills a queue of its own (gt_s, a 'geometry' of which only the queue is used) and each batch is handed to
   a thread on core 1, which works on the real one. The game waits for it where DraStic would have done the work at the
   latest: when it reads GXSTAT, a count or a matrix, at the end of the frame (the lists change hands), when the 3D starts,
   and for states. Same commands, same order, same results.
   A game that reads GXSTAT all the time (GTA Chinatown Wars, 300 times a frame) would only wait: while the waits take more
   than 6 tenths of the work, or it asks more than 100 times a frame, it is done as before. Also while the 3D of one
   screen takes core 1 for two frames (3D on both screens, one hidden, high resolution): there is no room left on it.
   TEST: DSFAST_GEO=0 off, 2 never turned off by itself. */
#define GT_CMDS 0x61ab4u                 /* the queue: commands, their parameters; pointers: 2 to the end of the complete */
#define GT_PARS 0x69ab4u                 /* commands, 2 to the end of all */
#define GT_PTRS (0x9000 + 2624)
#define GT_LEFT (0x9000 + 2697)          /* parameters still to come */
#define GT_HELD (0x9000 + 2705)          /* the game stopped at a command after SWAP_BUFFERS, kept at 0xe9ab4 */
#define GT_SWAP (0x9000 + 2706)
#define GT_BYTES 0xe9b00u
#define GT_SLOTS 4u
struct gt_slot { u32 n, np; u8 cmd[8192]; u32 par[16384]; };
static struct gt_slot *gt_slots;
#define GT_HOOKS 14
static u32 gt_t[GT_HOOKS][4] __attribute__((aligned(16)));
static u8 *gt_g, *gt_s, *gt_p;           /* DraStic's, ours; gt_p: ours while at work, or 0 */
static volatile int gt_head, gt_tail, gt_sleeps, gt_waits;
static int gt_mode = 1;
static u32 gt_work, gt_wait, gt_reads, gt_fr, gt_off, gt_busy;     /* of this window of 64 frames */
extern void *memmove(void *d, const void *s, unsigned int n);
extern void *calloc(unsigned int n, unsigned int m);

static void gt_orig(u8 *g) { ((void (*)(u8 *))(void *)gt_t[0])(g); }
static void gt_do(const u8 *cmd, u32 n, const u32 *par, u32 np)      /* complete commands, on the real one */
{
    u32 *q = (u32 *)(gt_g + GT_PTRS);
    memcpy(gt_g + GT_CMDS, cmd, n);
    memcpy(gt_g + GT_PARS, par, np);
    q[0] = q[2] = (u32)gt_g + GT_CMDS + n;
    q[1] = q[3] = (u32)gt_g + GT_PARS + np;
    gt_orig(gt_g);
}
static void *gt_thread(void *arg)
{
    (void)arg;
    sys3(97, 0, 0, -5);
    for (;;) {
        int t = gt_tail, spin;
        struct gt_slot *s;
        s64 t0;
        for (spin = 0; gt_head == t && spin < 300; spin++)
            __asm__ volatile("yield");
        while (gt_head == t) {
            gt_sleeps = 1;
            __sync_synchronize();
            if (gt_head == t)
                futex(&gt_head, 0 | 128, t, 0);
            gt_sleeps = 0;
        }
        __sync_synchronize();
        s = &gt_slots[(u32)t % GT_SLOTS];
        t0 = mono_us();
        gt_do(s->cmd, s->n, s->par, s->np);
        gt_work += (u32)(mono_us() - t0);
        __sync_synchronize();
        gt_tail = t + 1;
        __sync_synchronize();
        if (gt_waits)
            futex(&gt_tail, 1 | 128, 1, 0);
    }
    return 0;
}
/* until no more than 'left' batches are under way */
static void gt_until(int left)
{
    s64 t0;
    int spin;
    if (gt_head - gt_tail <= left)
        return;
    t0 = mono_us();
    for (spin = 0; gt_head - gt_tail > left && spin < 2000; spin++)
        __asm__ volatile("yield");
    while (gt_head - gt_tail > left) {
        int t = gt_tail;
        struct timespec ts = { 0, 20000000 };
        gt_waits = 1;
        __sync_synchronize();
        if (gt_head - t > left && t == gt_tail)
            futex(&gt_tail, 0 | 128, t, &ts);
        gt_waits = 0;
    }
    __sync_synchronize();
    gt_wait += (u32)(mono_us() - t0);
}
static void gt_sync(void)
{
    if (gt_p)
        gt_until(0);
}
/* the complete commands of our queue are handed over; what is left goes to its beginning (process_geometry) */
static void gt_push(int here)           /* here: done now, by the emulation (waking the other core for a few costs more) */
{
    u8 *cb = gt_s + GT_CMDS, *pb = gt_s + GT_PARS;
    u32 *q = (u32 *)(gt_s + GT_PTRS), n = q[0] - (u32)cb, np = q[1] - (u32)pb, rn = q[2] - q[0], rp = q[3] - q[1];
    if (n) {
        if (here || n > sizeof gt_slots->cmd || np > sizeof gt_slots->par) {
            gt_until(0);
            gt_do(cb, n, (u32 *)pb, np);
        } else {
            struct gt_slot *s;
            gt_until((int)GT_SLOTS - 1);
            s = &gt_slots[(u32)gt_head % GT_SLOTS];
            s->n = n;
            s->np = np;
            memcpy(s->cmd, cb, n);
            memcpy(s->par, pb, np);
            __sync_synchronize();
            gt_head++;
            __sync_synchronize();
            if (gt_sleeps)
                futex(&gt_head, 1 | 128, 1, 0);
            gt_batches++;
        }
    }
    if (rn)
        memmove(cb, (void *)q[0], rn);
    if (rp)
        memmove(pb, (void *)q[1], rp);
    q[0] = (u32)cb;
    q[1] = (u32)pb;
    q[2] = (u32)cb + rn;
    q[3] = (u32)pb + rp;
    gt_s[GT_SWAP] = 0;
}
static void gt_move(u8 *to, const u8 *from)       /* the queue and its state, from one to the other */
{
    const u32 *f = (const u32 *)(from + GT_PTRS);
    u32 *t = (u32 *)(to + GT_PTRS), rn = f[2] - (u32)from - GT_CMDS, rp = f[3] - (u32)from - GT_PARS;
    memcpy(to + GT_CMDS, from + GT_CMDS, rn);
    memcpy(to + GT_PARS, from + GT_PARS, rp);
    t[0] = f[0] - (u32)from + (u32)to;
    t[1] = f[1] - (u32)from + (u32)to;
    t[2] = f[2] - (u32)from + (u32)to;
    t[3] = f[3] - (u32)from + (u32)to;
    to[GT_LEFT] = from[GT_LEFT];
    to[GT_HELD] = from[GT_HELD];
    to[GT_SWAP] = from[GT_SWAP];
    *(u32 *)(to + 0xe9ab4) = *(const u32 *)(from + 0xe9ab4);
    *(u32 *)(to + 0xe9ab8) = *(const u32 *)(from + 0xe9ab8);
}
static void gt_empty(void)                         /* nothing in the real queue: everything is in ours */
{
    u32 *q = (u32 *)(gt_g + GT_PTRS);
    q[0] = q[2] = (u32)gt_g + GT_CMDS;
    q[1] = q[3] = (u32)gt_g + GT_PARS;
    gt_g[GT_LEFT] = gt_g[GT_HELD] = gt_g[GT_SWAP] = 0;
}
static void gt_begin(u8 *g)
{
    gt_g = g;
    *(u32 *)(gt_s + 0x9000 + 2584) = *(u32 *)(g + 0x9000 + 2584);       /* DraStic's 'system' */
    gt_move(gt_s, g);
    gt_empty();
    gt_p = gt_s;
}
static void gt_end(void)
{
    if (!gt_p)
        return;
    gt_until(0);
    gt_move(gt_g, gt_s);
    gt_p = 0;
}
/* what the game puts in the queue */
typedef u32 gt_fn(u8 *, u32, u32, u32);
static u32 gt_q1(u8 *g, u32 a, u32 b, u32 c) { return ((gt_fn *)(void *)gt_t[1])(gt_p ? gt_p : g, a, b, c); }
static u32 gt_q2(u8 *g, u32 a, u32 b, u32 c) { return ((gt_fn *)(void *)gt_t[2])(gt_p ? gt_p : g, a, b, c); }
static u32 gt_q3(u8 *g, u32 a, u32 b, u32 c) { return ((gt_fn *)(void *)gt_t[3])(gt_p ? gt_p : g, a, b, c); }
static u32 gt_q4(u8 *g, u32 a, u32 b, u32 c) { return ((gt_fn *)(void *)gt_t[4])(gt_p ? gt_p : g, a, b, c); }
static void gt_process(u8 *g)
{
    if (gt_p && g == gt_p)
        gt_push(0);
    else
        gt_orig(g);
}
/* what it reads */
static u32 gt_gxstat(u8 *g, u32 a, u32 b, u32 c)
{
    gt_reads++;
    if (gt_p) {
        gt_until(0);
        gt_push(1);
    }
    return ((gt_fn *)(void *)gt_t[5])(g, a, b, c);
}
static u32 gt_clip(u8 *g, u32 a, u32 b, u32 c) { gt_sync(); return ((gt_fn *)(void *)gt_t[6])(g, a, b, c); }
static u32 gt_dir(u8 *g, u32 a, u32 b, u32 c) { gt_sync(); return ((gt_fn *)(void *)gt_t[11])(g, a, b, c); }
static u32 gt_polys(u8 *g, u32 a, u32 b, u32 c) { gt_sync(); return ((gt_fn *)(void *)gt_t[12])(g, a, b, c); }
static u32 gt_verts(u8 *g, u32 a, u32 b, u32 c) { gt_sync(); return ((gt_fn *)(void *)gt_t[13])(g, a, b, c); }
/* The last commands of the frame, before the emulation waits for the 3D (split_finish_rendering) and not after it, when DraStic would work through
   them with the other core idle until the next picture starts (Ultimate Spider-Man: 2 of 21 ms). The lists being drawn are the other ones.
   TEST: DSFAST_GEO1=0 off */
static int gt_first = 1;

static void gt_early(u8 *g)
{
    s64 t0;
    const u32 *q = (const u32 *)(g + GT_PTRS);
    if (!gt_first || !gt_t[0][3])
        return;
    t0 = mono_us();
    if (gt_p) {
        if (gt_g != g)
            return;
        gt_until(0);
        gt_push(1);
    } else if (q[0] != (u32)g + GT_CMDS)
        gt_orig(g);
    gt_early_us += (u32)(mono_us() - t0);
}
/* the end of the frame */
static void gt_frame(u8 *g)
{
    s64 t_late = mono_us();
    if (gt_p) {
        gt_until(0);
        gt_push(1);
        g[GT_HELD] = gt_s[GT_HELD];                 /* a command held back is put in the queue there: in ours */
        *(u32 *)(g + 0xe9ab4) = *(u32 *)(gt_s + 0xe9ab4);
        *(u32 *)(g + 0xe9ab8) = *(u32 *)(gt_s + 0xe9ab8);
        gt_s[GT_HELD] = 0;
    }
    ((void (*)(u8 *))(void *)gt_t[7])(g);
    gt_late_us += (u32)(mono_us() - t_late);
    gt_frames++;
    gt_on_n += gt_p != 0;
    gt_busy += alt_cur == 1;
    if (++gt_fr < 64)
        return;
    gt_work_sum += gt_work >> 6;
    gt_wait_sum += gt_wait >> 6;
    gt_windows += gt_p != 0;
    if (gt_p && gt_mode == 1 && (gt_reads > 6400 || gt_busy > 16 || (gt_work > 6400 && gt_wait / 6 > gt_work / 10))) {
        gt_end();
        gt_off = gt_busy > 16 ? 4 : 28;             /* half a minute, then it is tried again */
        gt_offs++;
    } else if (!gt_p && gt_reads <= 6400 && gt_busy <= 16 && (!gt_off || !--gt_off))
        gt_begin(g);
    gt_work = gt_wait = gt_reads = gt_fr = gt_busy = 0;
}
/* states and reset: with everything in DraStic's own */
static u32 gt_load(u8 *g, u32 a, u32 b, u32 c)
{
    u32 r, on = gt_p != 0;
    gt_end();
    r = ((gt_fn *)(void *)gt_t[8])(g, a, b, c);
    if (on)
        gt_begin(g);
    return r;
}
static u32 gt_store(u8 *g, u32 a, u32 b, u32 c)
{
    u32 r, on = gt_p != 0;
    gt_end();
    r = ((gt_fn *)(void *)gt_t[9])(g, a, b, c);
    if (on)
        gt_begin(g);
    return r;
}
static u32 gt_reset(u8 *g, u32 a, u32 b, u32 c)
{
    gt_end();
    return ((gt_fn *)(void *)gt_t[10])(g, a, b, c);
}
static void gt_setup(void)
{
    static const struct { u32 at, first, second; } h[GT_HOOKS] = {
        { 0x0808253cu, 0xe16d42f0u, 0xe2804a09u },     /* process_geometry */
        { 0x080828a0u, 0xe16d41f0u, 0xe2804a09u },     /* queue_geometry_command */
        { 0x08082d50u, 0xe16d42f0u, 0xe2804a09u },     /* ... packed */
        { 0x08082e8cu, 0xe16d42f4u, 0xe2803a09u },     /* ... packed_multi */
        { 0x0808360cu, 0xe16d42f4u, 0xe2803a09u },     /* ... packed_multi_cycles */
        { 0x080826dcu, 0xe16d42f0u, 0xe2804a09u },     /* geometry_load_gxstat */
        { 0x0807e798u, 0xe16d41f0u, 0xe1a05000u },     /* geometry_load_clip_matrix_element */
        { 0x08082a2cu, 0xe16d42f4u, 0xe3002a6eu },     /* update_frame_geometry */
        { 0x08085e74u, 0xe3023008u, 0xe16d42f4u },     /* geometry_load_savestate */
        { 0x08086ed4u, 0xe16d42f4u, 0xe1a04001u },     /* geometry_store_savestate */
        { 0x08083e3cu, 0xe280ce43u, 0xe2803d13u },     /* reset_geometry */
        { 0x0807e7f8u, 0xe3510005u, 0xe2800a09u },     /* geometry_load_direction_matrix_element (the flags are kept) */
        { 0x0807e708u, 0xe52d4008u, 0xe1a04000u },     /* geometry_load_polygon_count */
        { 0x0807e758u, 0xe52d4008u, 0xe1a04000u },     /* geometry_load_vertex_count */
    };
    static void *const to[GT_HOOKS] = { (void *)gt_process, (void *)gt_q1, (void *)gt_q2, (void *)gt_q3, (void *)gt_q4, (void *)gt_gxstat,
                                  (void *)gt_clip, (void *)gt_frame, (void *)gt_load, (void *)gt_store, (void *)gt_reset, (void *)gt_dir,
                                  (void *)gt_polys, (void *)gt_verts };
    const char *e = getenv("DSFAST_GEO");
    unsigned long th;
    u8 *m;
    int i;
    if (e)
        gt_mode = e[0] - '0';
    if (getenv("DSFAST_GEO1"))
        gt_first = 0;
    if (!gt_mode)
        return;
    for (i = 0; i < GT_HOOKS; i++)
        if (((u32 *)h[i].at)[0] != h[i].first || ((u32 *)h[i].at)[1] != h[i].second)
            return;
    m = (u8 *)calloc(1, GT_BYTES + 128);             /* only the pages of the queue are ever touched */
    gt_slots = (struct gt_slot *)calloc(GT_SLOTS, sizeof *gt_slots);
    if (!m || !gt_slots || pthread_create(&th, 0, gt_thread, 0))
        return;
    gt_s = (u8 *)(((u32)m + 63) & ~63u);
    mprotect((void *)((u32)gt_t & ~4095u), 8192, 7);
    for (i = 0; i < GT_HOOKS; i++) {
        gt_t[i][0] = h[i].first;
        gt_t[i][1] = h[i].second;
        gt_t[i][2] = 0xe51ff004;
        gt_t[i][3] = h[i].at + 8;
    }
    flush_icache(gt_t, gt_t + GT_HOOKS);
    for (i = 0; i < GT_HOOKS; i++)
        patch(h[i].at, to[i]);
}
