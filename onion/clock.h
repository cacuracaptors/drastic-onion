/* ------------------------------------------------------------------ 30. automatic CPU clock
   Fewer MHz while there is time to spare, to save battery. The rule above all: the speed and the rhythm of the pictures must be
   those of the fixed clock; in doubt, the ceiling (the clock of the menu: 1800 MHz on the Mini Plus, 1600 on the others).
   - down: only after some seconds in which nearly the longest frame would take, in the lower clock, at most 62% of a refresh;
     straight to the lowest clock where that holds.
   - up: straight to the ceiling, and in the MIDDLE of the frame: at each line of the DS and each strip of the 3D, a frame that has
     already taken 72% of a refresh goes on at the ceiling. So at 1200 of 1800 MHz a frame of up to ~12.7 ms at the ceiling is still
     on time, even if nothing announced it.
   - a game of 30 pictures per second has one long frame and a short one: the two are counted together.
   - up soon after going down: the next wait doubles.
   The PLL is set here (the registers of OnionOS's cpuclock, same order, same divider: 800 to 2000 MHz): 0.1 to 0.4 ms.
   From the ports of Ocarina of Time and of the PS1 emulator. Kept for later, see ck_shown. TEST: DSFAST_CLOCK=1 on, 0 off;
   DSFAST_CLOCKMIN=MHz the lowest. */
static int ck_on, ck_shown;            /* ck_shown: with its line in the menu. Kept for later (Regis, 1/1/2027): it stays at the
                                          ceiling most of the time; only with config/.dsfast_autoclock or DSFAST_CLOCK */
static u32 ck_min = 1000, ck_hi, ck_cur, ck_limit, ck_n, ck_m1, ck_m2, ck_s1, ck_prev;
static volatile int ck_low;          /* under the ceiling */
static int ck_busy;
static u32 ck_ups, ck_mid, ck_downs, ck_sw_max, ck_fail, ck_seen;
static int ck_pair;                  /* the game is drawing 30 pictures per second */
static u64 ck_us[21];                /* time in each clock */
static s64 ck_t_down, ck_t_change, ck_t_log, ck_wait = 2000000;
static volatile unsigned short *ck_pll;

static int ck_set(u32 mhz)
{
    volatile unsigned short *p = ck_pll;
    u32 lpf;
    s64 t0;
    if (!p) {
        int fd = open("/dev/mem", 2 | 0x101000);
        if (fd < 0)
            return 0;
        p = (volatile unsigned short *)mmap(0, 4096, 3, 1, fd, 0x1f206000);
        close(fd);
        if (p == (volatile unsigned short *)-1)
            return 0;
        ck_pll = p;
    }
    if ((p[0x232] & 15) != 1 || mhz < 800 || mhz > 2000)     /* (the divider of 800 MHz and above) */
        return 0;
    lpf = 226492416u / mhz * 16;                              /* 432 MHz * 2^19 / (MHz / 16), as cpu_mhz reads it */
    t0 = mono_us();
    p[0x2a8] = 0;
    p[0x2ae] = 0xf;
    p[0x2a4] = (unsigned short)lpf;
    p[0x2a6] = (unsigned short)(lpf >> 16);
    p[0x2b0] = 1;
    p[0x2b2] |= 0x1000;
    p[0x2a8] = 1;
    while (!(p[0x2ba] & 1))
        if (mono_us() - t0 > 20000)
            return 0;
    p[0x2a0] = (unsigned short)lpf;
    p[0x2a2] = (unsigned short)(lpf >> 16);
    t0 = mono_us() - t0;
    if ((u32)t0 > ck_sw_max)
        ck_sw_max = (u32)t0;
    return 1;
}

static void ck_window(void) { ck_n = ck_m1 = ck_m2 = ck_s1 = 0; }

/* (the two 3D threads and the emulation can ask at the same time) */
static void ck_go(u32 mhz)
{
    s64 t;
    if (__atomic_exchange_n(&ck_busy, 1, __ATOMIC_ACQUIRE))
        return;
    if (mhz != ck_cur) {
        t = mono_us();
        if (ck_set(mhz)) {
            ck_us[ck_cur / 100 < 20 ? ck_cur / 100 : 20] += (u64)(t - ck_t_log);
            ck_t_log = t;
            if (mhz > ck_cur) {
                ck_ups++;
                ck_wait = t - ck_t_down < 4000000 ? (ck_wait < 4000000 ? ck_wait * 2 : 8000000) : 2000000;
            } else {
                ck_downs++;
                ck_t_down = t;
            }
            ck_cur = mhz;
            ck_low = mhz < ck_hi;
            ck_t_change = t;
        } else if (++ck_fail >= 3) {
            ck_on = 0;
        }
    }
    __atomic_store_n(&ck_busy, 0, __ATOMIC_RELEASE);
}

/* in the middle of the frame */
static void ck_check(void)
{
    if (ck_low && sync_end_us && mono_us() - sync_end_us - vid_wait_frame > (s64)ck_limit) {
        ck_mid++;
        ck_go(ck_hi);
    }
}

/* at the end of each frame. work: what it took, us; whole: an ordinary frame (not a menu, a load, the fast forward) */
static void ck_frame(u32 work, int whole, int pair)
{
    u32 iv = vsync_q8 ? vsync_q8 >> 8 : 16667, m, f, s;
    s64 t;
    if (!ck_on)
        return;
    if (!ck_cur) {                       /* the clock that launch.sh has set is the ceiling */
        ck_hi = ck_cur = (cpu_mhz() + 25) / 50 * 50;
        ck_t_log = ck_t_change = mono_us();
        if (ck_hi <= ck_min || ck_hi > 2000) {
            ck_on = 0;
            return;
        }
    }
    if (!whole) {
        if (ck_low)
            ck_go(ck_hi);
        ck_window();
        ck_prev = 0;
        return;
    }
    if (pair != ck_pair) {               /* many games have scenes of 30 and of 60: what was measured in one does not serve the other */
        ck_pair = pair;
        if (ck_low)
            ck_go(ck_hi);
        ck_window();
        ck_prev = 0;
        ck_seen = ck_ups + ck_downs;
        return;
    }
    if (ck_seen != ck_ups + ck_downs) {  /* the clock changed in this frame: it does not say anything */
        ck_seen = ck_ups + ck_downs;
        ck_window();
        ck_prev = work;
        return;
    }
    m = pair && ck_prev ? (work + ck_prev) / 2 : work;
    ck_prev = work;
    ck_n++;
    if (m > ck_m1) {
        ck_m2 = ck_m1;
        ck_m1 = m;
    } else if (m > ck_m2) {
        ck_m2 = m;
    }
    if (work > ck_s1)
        ck_s1 = work;
    if (ck_low) {
        if (m > iv * 72 / 100) {
            ck_go(ck_hi);
            ck_window();
            return;
        }
    }
    if (ck_n < 120)
        return;
    t = mono_us();
    if (ck_cur > ck_min && t - ck_t_change >= ck_wait) {
        f = ck_m2 * (ck_cur / 50) / (iv * 62 / 100) * 50 + 50;
        f = (f + 99) / 100 * 100;
        if (f < ck_min)
            f = ck_min;
        if (f + 100 <= ck_cur) {
            s = ck_s1 * (ck_cur / 50) / (f / 50);
            ck_limit = iv * 72 / 100;
            if (pair && s * 115 / 100 > ck_limit)
                ck_limit = s * 115 / 100 < iv * 160 / 100 ? s * 115 / 100 : iv * 160 / 100;
            ck_go(f);
        }
    }
    ck_window();
}

/* after a menu or a load: the clock may have been changed there */
static u32 ck_menu(u32 chip)
{
    if (!ck_on || !ck_cur)
        return chip;
    if (chip + 25 < ck_cur || chip > ck_cur + 25) {
        ck_hi = ck_cur = (chip + 25) / 50 * 50;
        ck_low = 0;
        ck_t_change = mono_us();
        ck_window();
        if (ck_hi <= ck_min || ck_hi > 2000)
            ck_on = 0;
    }
    return ck_hi;
}

static void ck_write(void *f)
{
    u32 tot = 0, sum = 0, i, k;
    if (!ck_cur)
        return;
    ck_us[ck_cur / 100 < 20 ? ck_cur / 100 : 20] += (u64)(mono_us() - ck_t_log);
    ck_t_log = mono_us();
    for (i = 0; i < 21; i++) {
        k = (u32)(ck_us[i] >> 16);          /* (units of 65 ms) */
        tot += k;
        sum += k * i;
    }
    if (!tot)
        return;
    log_printf(f, "automatic clock: average %u MHz, ceiling %u |", sum * 100 / tot, ck_hi);
    for (i = 0; i < 21; i++)
        if (ck_us[i] >> 16)
            log_printf(f, " %u: %u%%", i * 100, ((u32)(ck_us[i] >> 16) * 100 + tot / 2) / tot);
    log_printf(f, " | up %u (%u in the middle of a frame), down %u, slowest change %u us, failed %u\n", ck_ups, ck_mid, ck_downs, ck_sw_max, ck_fail);
}

/* for the menu (SDL_dsmenu_mmiyoo.h), which has the game stopped. what 0: to the ceiling, which is the clock the menu shows;
   1: on or off; 2: set it, and keep it for the next time */
#define CK_FILE "config/.dsfast_autoclock"
__attribute__((visibility("default"))) int dsfast_clock(int what, int v)
{
    if (!ck_shown)
        return -1;
    if (what == 0 && ck_low)
        ck_go(ck_hi);
    if (what == 2) {
        void *f = log_fopen(CK_FILE, "w");
        if (f) {
            log_printf(f, "%d\n", v != 0);
            log_fclose(f);
        }
        if (v && !ck_on) {
            ck_cur = ck_low = ck_fail = 0;      /* ck_frame starts from the clock the menu leaves */
            ck_window();
            ck_on = 1;
        } else if (!v) {
            ck_on = 0;
        }
    }
    return ck_on;
}
static void ck_setup(void)
{
    const char *q = getenv("DSFAST_CLOCK");
    void *f;
    int v = 0;
    if (q) {
        v = q[0] == '1';
        ck_shown = 1;
    } else if ((f = log_fopen(CK_FILE, "r"))) {
        if (log_scanf(f, "%d", &v) != 1)
            v = 0;
        log_fclose(f);
        ck_shown = 1;
    }
    if ((q = getenv("DSFAST_CLOCKMIN"))) {
        for (ck_min = 0; *q >= '0' && *q <= '9'; q++)
            ck_min = ck_min * 10 + (u32)(*q - '0');
        if (ck_min < 800)
            ck_min = 800;
    }
    ck_on = v == 1;
}
