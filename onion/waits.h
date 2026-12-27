/* TEST builds (-DDSFAST_WAITS): where each frame's time goes on the emulation thread. One record per frame, kept in memory and
   written at exit to dsfast_waits.bin (u32 x 32). Times in us; 'abs' = from the first frame. */
extern int pthread_cond_signal(pcond_t *c);
extern int pthread_cond_broadcast(pcond_t *c);
#define WT_N 4600
enum { WB, WE, W_CPU, W_PCPU, W_3DW, W_3DLAT, W_2DW, W_2DLAT, W_FLT, W_CSW, W_3S, W_B0, W_B1, W_C1W, W_C1C, W_C0W, W_C0C, W_NB,
       W_HOLD, W_HLAT, W_F0, W_F1, W_OTHW, W_MAXB, W_FL,
       W_PXT, W_PXO, W_PXA, W_COV };
static u32 wt_r[WT_N][32], wt_n;
static s64 wt_t0;
static int wt_main;
static u32 wt_c0, wt_p0, wt_u0[4];
static struct { volatile u32 s, b0, b1, w[2], c[2], n[2], hold, hlat, maxb; } wt3;
static struct { void *volatile c; volatile u32 t; } wt_sig[16];
static long sys3(long nr, long a, long b, long c);
static u32 wt_cpu(int clk) { struct timespec ts; clock_gettime(clk, &ts); return (u32)((s64)ts.tv_sec * 1000000 + ts.tv_nsec / 1000); }
static u32 wt_now(void) { return (u32)(mono_us() - wt_t0); }
static void wt_usage(u32 *u)
{
    long ru[20];
    sys3(77, 1, (long)ru, 0);                /* getrusage(RUSAGE_THREAD) */
    u[0] = ru[8]; u[1] = ru[9]; u[2] = ru[16]; u[3] = ru[17];
}
static void wt_frame_begin(s64 t)
{
    if (!wt_t0) {
        wt_t0 = t;
        wt_main = (int)sys3(224, 0, 0, 0);
    }
    if (wt_n >= WT_N)
        return;
    wt_r[wt_n][WB] = (u32)(t - wt_t0);
    wt_usage(wt_u0);
    wt_p0 = wt_cpu(2);
    wt_c0 = wt_cpu(3);
}
static void wt_frame_end(s64 t)
{
    u32 *r = wt_r[wt_n], u[4];
    if (!wt_t0 || wt_n >= WT_N)
        return;
    r[W_CPU] = wt_cpu(3) - wt_c0;
    r[W_PCPU] = wt_cpu(2) - wt_p0;
    r[WE] = (u32)(t - wt_t0);
    wt_usage(u);
    r[W_FLT] = (u[1] - wt_u0[1]) << 16 | ((u[0] - wt_u0[0]) & 0xffff);
    r[W_CSW] = (u[3] - wt_u0[3]) << 16 | ((u[2] - wt_u0[2]) & 0xffff);   /* involuntary, voluntary */
    wt_n++;
}
extern volatile u32 f3d_cnt[4] __attribute__((visibility("hidden")));
static volatile u32 wt_cov;
static void wt_3d_start(void)
{
    __builtin_memset((void *)&wt3, 0, sizeof wt3);   /* the 3D of the frame before is over (finish came first) */
    f3d_cnt[0] = f3d_cnt[1] = f3d_cnt[2] = wt_cov = 0;
    wt3.s = wt_now();
}
static void wt_bin(int core0, s64 w0, u32 c0, u32 n)
{
    u32 t = wt_now(), a = (u32)(w0 - wt_t0), d = t - a;
    int i = !core0;                          /* [1] = the 3D thread on core 1, [0] = the helper on core 0 */
    if (i && !wt3.b0)
        wt3.b0 = a;
    wt3.w[i] += d;
    wt3.c[i] += wt_cpu(3) - c0;
    wt3.n[i] += n;
    if (d > wt3.maxb)
        wt3.maxb = d;
    if (i || t > wt3.b1)
        wt3.b1 = t;
}
static void wt_covered(u8 *rt)               /* pixels of the bin with something drawn */
{
    u32 *d = (u32 *)(rt + 0x10000), k, n = 0;
    for (k = 0; k < 32 * 512; k++)
        n += (d[k] & 0xffffff) != 0xffffff;
    __sync_fetch_and_add(&wt_cov, n);
}
static u32 wt_f0;
static void wt_fin_begin(s64 t) { wt_f0 = (u32)(t - wt_t0); }
static void wt_fin_end(void)
{
    u32 *r = wt_r[wt_n];
    if (wt_n >= WT_N)
        return;
    r[W_3S] = wt3.s; r[W_B0] = wt3.b0; r[W_B1] = wt3.b1;
    r[W_C1W] = wt3.w[1]; r[W_C1C] = wt3.c[1]; r[W_C0W] = wt3.w[0]; r[W_C0C] = wt3.c[0];
    r[W_NB] = wt3.n[0] << 16 | wt3.n[1];
    r[W_HOLD] = wt3.hold; r[W_HLAT] = wt3.hlat;
    r[W_F0] = wt_f0; r[W_F1] = wt_now(); r[W_MAXB] = wt3.maxb; r[W_FL]++;
    r[W_PXT] = f3d_cnt[0]; r[W_PXO] = f3d_cnt[1]; r[W_PXA] = f3d_cnt[2]; r[W_COV] = wt_cov;
}
static void wt_mark(pcond_t *c)
{
    int i;
    for (i = 0; i < 15 && wt_sig[i].c && wt_sig[i].c != (void *)c; i++)
        ;
    wt_sig[i].c = c;
    wt_sig[i].t = wt_now();
}
static u32 wt_lat(pcond_t *c, u32 a, u32 b)  /* from the signal to the return of the wait */
{
    int i;
    for (i = 0; i < 16; i++)
        if (wt_sig[i].c == (void *)c)
            return (int)(wt_sig[i].t - a) >= 0 && (int)(b - wt_sig[i].t) >= 0 ? b - wt_sig[i].t : 0;
    return 0;
}
int pthread_cond_signal(pcond_t *c)
{
    static int (*real)(pcond_t *);
    if (!real) real = (int (*)(pcond_t *))dlsym(RTLD_NEXT, "pthread_cond_signal");
    wt_mark(c);
    return real(c);
}
int pthread_cond_wait(pcond_t *c, pmutex_t *m)
{
    static int (*real)(pcond_t *, pmutex_t *);
    u32 ra = (u32)__builtin_return_address(0), a, b;
    int r;
    if (!real) real = (int (*)(pcond_t *, pmutex_t *))dlsym(RTLD_NEXT, "pthread_cond_wait");
    if (!wt_t0 || wt_n >= WT_N || ra < 0x08028000u || ra >= 0x08079000u)
        return real(c, m);
    a = wt_now();
    r = real(c, m);
    b = wt_now();
    if (ra >= 0x08078b68u && ra < 0x08078bf0u) {         /* video_3d_finish_rendering: the emulation waits for the 3D */
        wt_r[wt_n][W_3DW] += b - a;
        wt_r[wt_n][W_3DLAT] += wt_lat(c, a, b);
    } else if (ra >= 0x08035e38u && ra < 0x0803605cu) {  /* video_render_scanlines: it waits for the other 2D engine */
        wt_r[wt_n][W_2DW] += b - a;
        wt_r[wt_n][W_2DLAT] += wt_lat(c, a, b);
    } else if (ra >= 0x08078394u && ra < 0x080788e4u) {  /* update_frame_3d_4x: core 1 done, waits for the helper on core 0 */
        wt3.hold += b - a;
        wt3.hlat += wt_lat(c, a, b);
    }
    return r;
}
static void wt_write(void)
{
    extern void *wt_fopen(const char *, const char *) __asm__("fopen");
    extern unsigned int wt_fwrite(const void *, unsigned int, unsigned int, void *) __asm__("fwrite");
    extern int wt_fclose(void *) __asm__("fclose");
    void *f = wt_fopen("dsfast_waits.bin", "wb");
    if (!f)
        return;
    wt_fwrite(wt_r, sizeof wt_r[0], wt_n, f);
    wt_fclose(f);
}
