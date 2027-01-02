/* libdsfast: speed fixes for DraStic r2.5.0.4 with steward-fu's SDL2 layer (v1.8) on the Miyoo Mini,
 * loaded with LD_PRELOAD by the DraStic launcher:
 *
 * 1. Frame limiter (system_frame_sync, 0x08006850) rewritten in C with the original's behaviour, except
 *    for sleeping. The Miyoo's kernel timer ticks every 10 ms (no high resolution timers), so every
 *    sleep, even the SDL_Delay(0) DraStic uses to yield, lasts until a tick: ~5 ms on average, a third of
 *    a frame. Here a wait sleeps only the part that is safe (wait - 11 ms) and spins on the clock for the
 *    rest, and a zero wait does nothing. Measured: 48.8 -> 56.3 frames/s in Mario Kart DS with every frame
 *    drawn, and with threaded_3d the race stays at 60.
 *
 * 2. Page flip without blocking. The SDL layer's video thread composes the screen (~4 ms) and then waits
 *    in FBIOPAN_DISPLAY for the vsync (7-10 ms); frames DraStic finishes meanwhile are dropped. Here the
 *    framebuffer gets 3 pages and the flip is handed to our own thread, which waits for the vsync; the
 *    SDL layer goes on composing the next frame in the third page. At most one flip is pending, so the
 *    page being composed is never on screen. Measured: 34-44 -> 55-58 new frames on screen per second.
 *    On exit the screen goes back to page 0 and 2 pages, as the system expects.
 *
 * 3. Video thread woken on time. The SDL layer's video thread polls for a new frame with usleep(0), which
 *    here lasts until the next 10 ms tick: a finished frame waited 0-10 ms before being drawn, and the next
 *    frame was dropped if it came meanwhile. Here usleep(0) waits on a futex that the limiter signals as
 *    soon as DraStic finishes a frame. Drawing also moves out of the time DraStic is emulating, so the
 *    emulation itself got faster (10.1 instead of 11.3 ms per frame on average).
 *
 * 4. The limiter follows the screen. The panel refreshes at ~59.67 Hz, not 60: emulating at 60 left one
 *    frame every 3 s with nowhere to go. The flip thread measures the refresh period and the limiter uses
 *    it (3 x period, kept within 58-61.2 Hz), unless frame_interval is set in drastic.cfg.
 *    Measured with 3 and 4 together, recorded race: 95.9% -> 99.8-99.9% of screen refreshes show the next
 *    frame exactly (no frame lost or repeated), longest perfect stretch 3 s -> 24-37 s.
 *
 * 5. Sound stretched by the same 0.55% so that it keeps up with the sound chip (see below).
 *
 * 6. Threads placed on the two cores. Left to the scheduler, DraStic's 3D thread, the SDL layer's audio and
 *    video threads and the flip thread kept landing on the emulation's core and pushing it aside. Here the
 *    emulation, DraStic's 2D render thread (it hands the frame over and waits, so it must share the core)
 *    and the flip thread stay on core 0; the 3D thread(s) and every other thread go to core 1.
 *    Measured at 1600 MHz, recorded race: 12.34 -> 10.75 ms per frame on average, frames over 16.7 ms
 *    5.3% -> 0.2%, worst 26 -> 21.7 ms, exact frames 97.93% -> 99.83%, longest perfect stretch 8 s -> 91 s.
 *
 * 7. The SDL layer's video thread runs at nice -10, so that on core 1 it goes ahead of the 3D thread as soon
 *    as a frame is ready. Measured with runs taken back to back: exact frames Mario Kart (1600 MHz)
 *    99.20 -> 99.44%, Zelda Phantom Hourglass 99.41 -> 99.76%, GTA Chinatown Wars 98.3-98.6 -> 98.93%.
 *
 * 8. The hidden screen is not drawn. In the SDL layer's single-screen layouts (S0/S1 show only DraStic's
 *    screen 1) the other screen was drawn line by line for nothing. (Beta 4: never in the high-resolution 3D
 *    mode, where skipping a screen drew garbage on both.)
 *    render_scanline, the only per-line drawing call, now skips the 2D engine whose output is the hidden
 *    screen (compared by pointer, so it works whichever screen the player put where), unless that engine is
 *    doing a display capture, which the game reads back. Register events and the rest of the line loop
 *    still run, so nothing is off when the layout changes back. Only with the libSDL2 v1.8 build.
 *    Measured, Mario Kart DS at 1600 MHz in layout S0, runs back to back: 11.39 -> 10.82-10.94 ms per frame.
 *    When the hidden screen is engine A's (the 3D one) for 8 frames in a row without capture, the 3D of the
 *    frame is not rendered either (games with 3D on both screens alternate every frame and never qualify;
 *    checked with Zelda Spirit Tracks' opening). Mario Kart DS showing only the map: 10.23 -> 8.41 ms.
 *
 * 9. Menus without lag. DraStic's menus (MENU+SELECT, MENU+START) draw without going through the limiter, so
 *    the video thread's wait from 3 timed out every time (20 ms) and the menus answered late. When no frame
 *    has been emulated for 100 ms, usleep(0) only yields. Checked by Regis: menus answer at once.
 *
 * 11. 3D split over both cores only when the emulation keeps waiting for the 3D (see section 11 below).
 *
 * 12. Frameskip only for real peaks. With frameskip on, DraStic skips drawing the next frame as soon as the
 *     emulation is 3 ms late, which on this device happens on frames that would still make the vsync. Here
 *     the threshold is 6 ms. Zelda Spirit Tracks' opening (frames 300-5600, frameskip auto, value 1):
 *     1800 MHz: skipped frames 223-283 -> ~110, shown 57 -> 58.5/s, exact flips 97.3 -> 98.8%;
 *     1600 MHz: skipped 749 -> 470, shown 51.7 -> 54.7/s, exact flips 92.0 -> 94.3%. At 7 ms and above
 *     repeated frames (slowdown) appear at 1600 MHz, so 6 ms is the limit.
 *     1.0: 22 ms. With 3 pages, the video thread waited for (vid_room) and the pair pacing of 30-fps games, 6 ms
 *     left out frames that would have been on time. High resolution, automatic, value 1, 6 -> 22 ms (2-4 rounds):
 *     GTA 1800 MHz 58 -> 15 frames left out, 1600 MHz 121 -> 41; Mario Kart DS 1400 MHz 174 -> 96; Spirit Tracks'
 *     opening 1600 MHz 2128 -> 1876, exact flips 1355 -> 1832; same game speed. At 32 ms Spirit Tracks slows
 *     down by 2%, so 22 ms is the limit.
 *
 *
 * 13. A clock that never jumps back (see section 1): DraStic's own clock jumped back 4295 s every ~71.6 minutes
 *     of play and whenever the system time changed, and the limiter then waited for the whole jump (the game
 *     froze). Reproduced by moving the system clock back 20 s four times during Mario Kart DS: frozen 20 s every
 *     time before, 61-62 frames/s throughout after.
 *
 * 2b. (Beta 3) The page flip (2) and the panel measurement (4) also work with the 752x560 screen of the Mini v4
 *     and Flip; before, both were left out there (only 480 lines were accepted) and the limiter stayed at 60 Hz.
 *     Measured on a Mini Plus with the screen set to 752x560, Mario Kart DS, 70 s: frames lost on the way to the
 *     screen 103 of 4116 (old flip) -> 1 of 4113. With a plain flip the panel is now measured too.
 *
 * 14. (Beta 3) The SDL layer's Blur/Pixel choice (MENU+B) is remembered between sessions, and dsfast.log (next to
 *     launch.sh) gets a short summary on exit (screen mode, flip mode, panel refresh, frames per second).
 *
 * 15. (Beta 4) Settings of the SDL menu (MENU+START) that it never saved are kept: the CPU clock and the screen the
 *     stylus is on (config/.dsfast_cpuclock and .dsfast_touchpad, applied by launch.sh).
 *
 * 16. (Beta 4) The copy of the screens for the SDL video thread (sdl_update_screen: cache flush, 2D accelerator
 *     copy and its wait) runs on core 1 instead of the emulation thread (see section 16). Recorded Mario Kart DS
 *     race, 640x480, 1800 MHz: frames over 33 ms 10 -> 2-3, p99.9 29 -> 18-19 ms, frames skipped 14 -> 3-6,
 *     frames 2 or more refreshes on screen 20 -> 6-9 (average emulation time per frame 8.4 -> 9.0-9.2 ms).
 *
 * 17. DSFAST_PROF=1: per-frame timing of the 2D, the 3D and the waits in dsfast.log, for studies.
 *
 * 18-20. (Beta 5) High-resolution 3D (hires_3d = 1): the 4x polygon flush is redrawn in NEON (now f3d_v8.h,
 *     see 18b; launch.sh sets DSFAST_FAST3D=3) and the vertex
 *     lighting loop runs in NEON (bit-exact). With ksielick's PR 7 (hidden Engine B skipped, 3D bins shared
 *     between the cores, thread priorities): GTA Chinatown Wars, recorded drive, 2315 -> 3359 frames on screen
 *     in 75 s, frames over 33 ms 150 -> 16. The thread priorities of PR 7 apply only while hires_3d is on: at 1x
 *     they cost 0.3 ms per frame (MKDS), so there every thread stays at nice 0 as in Beta 4.
 *     A delay over 100 ms is dropped instead of being made up by running fast (a game sped up for a while after
 *     a slow stretch, e.g. switching from high resolution with fixed frameskip to low resolution), and sound
 *     resyncs after an 80 ms gap (ksielick's PR 5) instead of 200 ms.
 *
 * All act only inside the drastic executable (programs it starts inherit LD_PRELOAD). */
typedef unsigned char u8;
typedef unsigned int u32;
typedef int s32;
typedef long long s64;
typedef unsigned long long u64;

extern long readlink(const char *path, char *buf, unsigned long len);
extern int mprotect(void *addr, unsigned long len, int prot);
extern void *dlsym(void *handle, const char *name);
typedef struct { int __size[6]; } pmutex_t;   /* glibc ARM pthread_mutex_t */
typedef struct { int __size[12]; } pcond_t;   /* glibc ARM pthread_cond_t */
extern int pthread_mutex_lock(pmutex_t *m);
extern int pthread_mutex_unlock(pmutex_t *m);
extern int pthread_cond_wait(pcond_t *c, pmutex_t *m);
extern int pthread_cond_broadcast(pcond_t *c);
extern int pthread_create(unsigned long *t, void *attr, void *(*fn)(void *), void *arg);
#define RTLD_NEXT ((void *)-1l)

static int active;
struct timespec { long tv_sec; long tv_nsec; };
extern int clock_gettime(int clk, struct timespec *ts);
static s64 mono_us(void) { struct timespec ts; clock_gettime(1, &ts); return (s64)ts.tv_sec * 1000000 + ts.tv_nsec / 1000; }

/* ------------------------------------------------------------------ 3. video thread wake-up */

static volatile int frame_seq;
static long futex(volatile int *addr, int op, int val, struct timespec *ts)
{
    register long r0 __asm__("r0") = (long)addr;
    register long r1 __asm__("r1") = op;
    register long r2 __asm__("r2") = val;
    register long r3 __asm__("r3") = (long)ts;
    register long r7 __asm__("r7") = 240; /* futex */
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r7) : "memory");
    return r0;
}
static volatile s64 last_frame_us;
static u32 frames_n;
static void frame_ready(void)
{
    frames_n++;
    last_frame_us = mono_us();
    __sync_fetch_and_add(&frame_seq, 1);
    futex(&frame_seq, 1 | 128, 0x7fffffff, 0);   /* FUTEX_WAKE_PRIVATE */
}
static int copy_mode;
/* the video thread has a frame in hand (from the hand-off until it asks for the next one); see vid_room */
static volatile int vid_busy, vid_loops, vid_waiter;
static u32 vid_waits, vid_wait_us;
static s64 vid_wait_frame;          /* of this frame: not work, see dsfast_system_frame_sync */
static int (*real_usleep)(unsigned int);
static long sys3(long nr, long a, long b, long c);
int usleep(unsigned int us)
{
    static int seen;
    if (!real_usleep)
        real_usleep = (int (*)(unsigned int))dlsym(RTLD_NEXT, "usleep");
    if (us == 0 && active) {      /* only the SDL layer's video thread sleeps 0 */
        int s = frame_seq;
        static int raised;
        vid_busy = 0;
        __sync_fetch_and_add(&vid_loops, 1);
        if (vid_waiter)
            futex(&vid_loops, 1 | 128, 0x7fffffff, 0);
        if (!raised) {
            /* 7. It shares core 1 with DraStic's 3D thread: let it go first when a frame is ready (nice -10). */
            raised = 1;
            sys3(97, 0, 0, -10);   /* setpriority(PRIO_PROCESS, this thread, -10) */
        }
        if (copy_mode != 3 && mono_us() - last_frame_us > 100000) {
            /* no emulated frame for 100 ms: a menu is open and draws without system_frame_sync, so nobody
               would wake us; yield instead of sleeping (a sleep here lasts up to the next 10 ms tick). With the
               rebuilt SDL the hand-off wakes this thread in the menus too (dsfast_update_screen_wake): yielding there
               only kept a whole core busy for as long as a menu was open */
            sys3(158, 0, 0, 0);   /* sched_yield */
            seen = frame_seq;
            return 0;
        }
        if (s == seen) {
            struct timespec ts = { 0, 20000000 };
            futex(&frame_seq, 0 | 128, s, &ts);    /* FUTEX_WAIT_PRIVATE */
        }
        seen = frame_seq;
        return 0;
    }
    return real_usleep(us);
}

/* refresh period measured by the flip thread, in 1/256 us; 0 until known */
static volatile u32 vsync_q8;
static int gl_mode;
static volatile u32 gl_calls, gl_verts, gl_bad, gl_badv;
static u32 split_n, split_on;   /* 11: 3D frames, frames split (for dsfast.log) */

#include "sound.h"

/* ------------------------------------------------------------------ 1. frame limiter */

#define FN_SYSTEM_FRAME_SYNC   0x08006850u
#define FN_GET_TICKS_US        0x080a7d50u
static void (*get_ticks_us)(s64 *t) = (void (*)(s64 *))FN_GET_TICKS_US;
static void (*delay_us)(u32 us) = (void (*)(u32))0x080a7dc0u;
static u32 (*audio_buffer_state)(void *a) = (u32 (*)(void *))0x080aa718u;
static void (*audio_buffer_force_feed)(void *a) = (void (*)(void *))0x080aa760u;

/* DraStic's get_ticks_us() reads the wall clock (gettimeofday), computes (s32)tv_sec * 1000000 and
   sign-extends bit 31, jumping -4295 s every ~71.6 minutes (2^32 us), and it also jumps whenever the
   system time is changed. A jump back during the limiter's wait froze the game for the size of the jump.
   Replace it with 64-bit CLOCK_MONOTONIC via mono_us(). Reported and fixed by Kmieciu4ever (PR #1). */
static void dsfast_get_ticks_us(s64 *t) { *t = mono_us(); }

#define CFG(s, off)    (*(u32 *)((char *)(s) + 0x85000 + (off)))
#define CFG_THREADED_3D 0x790
#define SKIP_TYPE      0x768
#define SKIP_VALUE     0x76c
#define FAST_FORWARD   0x784
#define FRAME_INTERVAL 0x7b0
#define F(s, off)      (*(u8 *)((char *)(s) + 0x2aea000 + (off)))
#define AUDIO_MODE     0xe6a  /* paced by the sound buffer instead of the timer */
#define AUDIO_COUNT    0xe6b
#define SKIP_NEXT      0xe6c  /* the next frame is not drawn */
#define TOGGLE         0xe6d
#define COUNT2         0xe6e
#define SKIPPED        0xe6f  /* frames skipped in a row */

/* times in 1/3 microsecond, as DraStic keeps them */
extern char *getenv(const char *name);
/* 18. Wake on the vsync instead of spinning (DSFAST_VSWAIT=1, under test). Sleeps here last until the next
   10 ms tick (no high-resolution timers: usleep(100..8000) all measured 10 ms), so the wait slept to 11 ms
   before the target and spun the rest: ~13% of the emulation thread's time in samples (GTA), on the core it
   shares with the 2D thread and the first 3D helper. A second thread in FBIO_WAITFORVSYNC was tried and
   starved the flips (FBIOPAN_DISPLAY waited 0.8 s each): only the flip thread may wait for the vsync.
   So: the flip thread wakes the limiter when its FBIOPAN_DISPLAY returns (at a refresh), the limiter's
   target is pulled slowly onto the refreshes (at most 100 us per frame), and while a flip is on its way the
   limiter sleeps until it returns instead of spinning. Without a flip in flight it sleeps and spins as before. */
static volatile int vs_seq, vs_inflight;
static volatile s64 vs_last;
static int vs_mode;                 /* 0 off (DSFAST_VSWAIT=0), 1 wake only, 2 wake + align (default) */
static u32 vs_waits, vs_woke, vs_spun;
static void vs_setup(void)
{
    static int done;
    if (!done) {
        done = 1;
        {
            char *e = getenv("DSFAST_VSWAIT");
            vs_mode = !e ? 2 : e[0] == '0' ? 0 : e[0] == '1' ? 1 : 2;   /* default: wake + align */
        }
    }
}
/* called by the flip thread when FBIOPAN_DISPLAY returns */
static void vs_refresh(s64 t)
{
    vs_last = t;
    __sync_fetch_and_add(&vs_seq, 1);
    if (vs_mode)
        futex(&vs_seq, 1 | 128, 0x7fffffff, 0);     /* FUTEX_WAKE_PRIVATE */
}
/* the target (us) moved onto the refresh grid, at most 100 us per frame; returns the shift in us */
static s32 vs_align(s64 tgt_us)
{
    u32 per = vsync_q8 >> 8;
    s64 last = vs_last;
    s32 e;
    if (vs_mode != 2 || per < 15000 || !last || tgt_us - last > 2000000 || tgt_us < last)
        return 0;
    e = (s32)((u32)(tgt_us - last) % per);      /* 0..per-1 after a refresh */
    if (e < (s32)per / 2)
        return e > 100 ? -100 : -e;
    e = (s32)per - e;
    return e > 100 ? 100 : e;
}
/* 1 if woken by a refresh at the target, 0 to sleep and spin the rest as before */
static int vs_wait(s64 end)
{
    vs_waits++;
    for (;;) {
        int s = vs_seq;
        u32 per = vsync_q8 >> 8;
        s64 t = mono_us(), nv;
        struct timespec ts = { 0, 40000000 };
        if (t >= end - 300) {
            vs_woke++;
            return 1;
        }
        if (!vs_inflight || per < 15000) {
            vs_spun++;
            return 0;
        }
        {
            s64 last = vs_last;                     /* when the flip on its way returns */
            u32 d = t - last < 1000000 ? (u32)(t - last) : 0;
            nv = last + (s64)((d / per + 1) * per);
        }
        if (nv > end + 300) {
            vs_spun++;
            return 0;
        }
        futex(&vs_seq, 0 | 128, s, &ts);           /* FUTEX_WAIT_PRIVATE until the flip returns */
    }
}

/* This kernel wakes nobody between two ticks (10 ms): every sleep, however short, ends at the next one. The wait for the next
   frame was spent looking at the clock unless more than 11 ms were left: 20 to 45% of the time of the emulation thread in
   light games (Pokemon Black, LEGO Batman 2, Super Mario 64). The ticks always come at the same place of the clock, so it is
   known when the next one is: if that is before the end, sleep until it, and only look at the clock for the rest. The end is
   as exact as before. TEST: DSFAST_TICK=0. */
#define TICK_US 10000
static int tick_mode = 1, tick_ok;
static s64 tick_at;                /* a moment when a tick came */
static u32 alt_breaks, alt_again;
static u32 tick_n, tick_bad, tick_slept10, tick_spun10;
static void tick_sleep(s64 *t)
{
    s64 a = *t, b;
    s32 d;
    usleep(1);
    b = mono_us();
    *t = b;
    tick_n++;
    tick_slept10 += (u32)(b - a) / 10;
    if (b - a > TICK_US + 500)
        tick_bad++;                /* somebody else had the processor */
    d = (s32)((u32)(b - tick_at) % TICK_US);
    if (d > TICK_US / 2)
        d -= TICK_US;
    /* the earliest one is the right one: a thread can wake up late, never early; 1 us of slack for each, to follow */
    if (!tick_ok || b - tick_at > 2000000000)
        tick_at = b;
    else
        tick_at = d <= 0 ? b : b - d + 1;
    tick_ok = 1;
}
static void wait_us(u32 us)
{
    s64 end, t, a;
    if (!us)
        return;
    end = mono_us() + us;
    if (vs_mode && vs_wait(end))
        return;
    t = mono_us();
    if (tick_mode) {
        while (!tick_ok || end - t > TICK_US + 1000)     /* (the first time only to learn when they come) */
            tick_sleep(&t);
        if (tick_ok && end - t > 1500) {
            u32 left = TICK_US - (u32)(t - tick_at) % TICK_US;       /* until the next tick */
            if (left > 1000 && t + left + 300 < end)                 /* (right before or after one it is not certain which) */
                tick_sleep(&t);
        }
    } else if (end - t > 11000)
        delay_us((u32)(end - t) - 11000);
    a = t;
    do
        t = mono_us();
    while (t < end);
    tick_spun10 += (u32)(t - a) / 10;
}

static u32 resync_n, resync_ms;   /* frames that fell >100 ms behind: debt dropped (dsfast.log) */
/* 30-fps pair pacing (ksielick's PR 4, DSFAST_NO_PAIR30=1 to disable): a 30-fps game alternates a light
 * frame and a heavy 3D frame; after a light frame, lend up to one refresh of the wait to the heavy frame. */
static s64 prev_work_us;
static u32 pair30_score, pair30_lent;
static int no_pair30;
static s32 late_lim = -66000;      /* TEST: DSFAST_LATE=ms */
static u32 tex_n, tex_us, eb_n;
static u32 es_n, es_bad, es_late, es_gain;       /* section 53 */
static volatile int es_on, es_abort;
static int es_spoil, es_win, es_k, es_pred;
static void es_start(void);
static int es_mode4;
static u32 es_why[56];
static void es_twice(u8 *v);
static char es_txt[1200];
extern int snprintf(char *, unsigned int, const char *, ...);
static void es_stop(void);
static void es_check(const u8 *v);
static u32 es_ncmp, es_ndif;
static int es_keep(u8 *v3d, u32 arg);
static u32 gt_batches, gt_frames, gt_on_n, gt_work_sum, gt_wait_sum, gt_windows, gt_offs;     /* section 26 */
static u32 vrj_calls, vrj_pages, vrj_split, tri_n;
static u32 alt_off_n, alt_late_n, ov_n, bins_us, pr_n, pr_miss, rep_n, pr_hist;
static int alt_cur;                /* section 24 */
static int hold_mode = 2;          /* TEST: DSFAST_HOLD=0 never, 1 only while the frames take turns without a miss */
static volatile int hold_on;       /* a picture for the screen every second frame, no more: 30-fps pairs, 3D on both screens */
/* How even the speed of the game is: every 16 frames (about a quarter of a second), the real time they took. spd_hist: under 85%
   of the DS's speed, 85-92, 92-97, 97-103 (right), 103-108, over 108; spd_chg: change from one quarter to the next */
static u32 spd_hist[6], spd_chg, spd_n, spd_min = 1000;
static void speed_follow(s64 now)
{
    static s64 from;
    static u32 n, before;
    u32 d, v;
    if (!from || now - from > 2000000 || n >= 16) {
        d = from ? (u32)(now - from) : 0;
        if (n >= 16 && d < 1000000) {
            v = 16 * 16713u * 100 / (d / 10);          /* 1000 = the DS's own */
            spd_hist[v < 850 ? 0 : v < 920 ? 1 : v < 970 ? 2 : v < 1030 ? 3 : v < 1080 ? 4 : 5]++;
            if (before)
                spd_chg += v > before ? v - before : before - v;
            if (v < spd_min && spd_n > 8)
                spd_min = v;
            before = v;
            spd_n++;
        } else
            before = 0;
        from = now;
        n = 0;
    }
    n++;
}
static u32 left_hist;              /* 1: the frame brought no picture (the same as before, or left out) */
static volatile u32 pic_drawn;     /* the frame whose lines were drawn last */
static int rep_set;                /* SKIP_NEXT was set by k2_lines, for the frame that ends here only */
static u32 f3d_xn[8], f3d_xbad[8], f3d_chk_on, f3d_xsamp, f3d_xsn;   /* TEST: DSFAST_F3DXS=n, mode 4: only 1 in n of the new kinds checked */
static int too_late;               /* over the limit of the automatic frameskip, see section 24 */
static int is_30fps;               /* the pair pacing is at work */
/* Automatic frameskip, how late is too late. A game that has time to spare on average (heavy = 0) pays a peak back by
   itself in the next frames: only a longer delay leaves a frame out. While the average of the frames that are drawn is
   over one refresh the delay can only grow: late_lim. TEST: DSFAST_AUTO=0 always late_lim, 1 by the load, 2 also every
   second frame left out, evenly, while the load lasts (worse rhythm); DSFAST_LATEHI=ms. */
static int auto_mode = 1, heavy, steady;
static s32 late_hi = -180000;      /* 60 ms, measured: 30 and 45 change the rhythm more often, 90 has longer stops */
static u32 load_q5, heavy_n, steady_n;       /* average emulation time of the drawn frames, us * 32 */
static void load_follow(void *sys, s64 work_us)
{
    u32 iv = vsync_q8 ? vsync_q8 >> 8 : 16667, w;
    if (work_us <= 0 || work_us >= 150000) {
        load_q5 = 0;
        heavy = steady = 0;
        return;
    }
    if (F(sys, SKIP_NEXT))                   /* (still about the frame that ends here) */
        return;
    load_q5 = load_q5 ? load_q5 + (u32)work_us - (load_q5 >> 5) : (u32)work_us << 5;
    w = load_q5 >> 5;
    heavy = w > (heavy ? iv - iv / 16 : iv);
    steady = w > (steady ? iv - iv / 10 : iv + iv / 20);
}
static int room_mode = 1;          /* TEST: DSFAST_ROOM=0 as before, see vid_room */
static void frame_sync(void *sys, s64 work_us)
{
    s64 *target = (s64 *)((char *)sys + 0x2aeae50);
    void *audio = (char *)sys + 0x1566000;
    u32 skip_type, skip_value, interval, astate;
    s32 delta;
    int late;
    s64 t, now, tgt;

    if (work_us > 0 && work_us < 150000) {
        if ((work_us < 12000 && prev_work_us > 18000) || (work_us > 18000 && prev_work_us < 12000)) {
            if (pair30_score < 16)
                pair30_score += 2;
        } else if (pair30_score > 0) {
            pair30_score--;
        }
        prev_work_us = work_us;
    } else {
        pair30_score = 0;
        prev_work_us = 0;
    }
    is_30fps = !no_pair30 && pair30_score >= 6;

    load_follow(sys, work_us);
    interval = CFG(sys, FRAME_INTERVAL);
    astate = audio_buffer_state(audio);
    skip_type = CFG(sys, SKIP_TYPE);
    skip_value = CFG(sys, SKIP_VALUE);
    get_ticks_us(&t);
    now = t * 3 - target[-1];
    if (!interval) {
        u32 q = vsync_q8;
        interval = 50000;
        if (q) {
            interval = (q * 3 + 128) >> 8;
            if (interval < 49000)
                interval = 49000;
            if (interval > 51700)
                interval = 51700;
        }
    }
    *target += interval;
    tgt = *target;
    if (vs_mode && !CFG(sys, FAST_FORWARD) && !F(sys, AUDIO_MODE)) {
        s32 d3 = (s32)((u32)tgt - (u32)now);
        if (d3 > -150000 && d3 < 150000) {
            *target += (s64)(vs_align(t + d3 / 3) * 3);
            tgt = *target;
        }
    }
    if (CFG(sys, FAST_FORWARD)) {
        *target = now;
        tgt = now;
        if (*(u32 *)((char *)sys + 0x898e0) == 0) {
            skip_type = 1;
            skip_value = 6;
        }
    }

    if (F(sys, AUDIO_MODE)) {
        if (F(sys, AUDIO_COUNT) == 20) {
            audio_buffer_force_feed(audio);
            tgt = *target;
            goto dry;
        }
        if (astate == 0)
            goto dry;
        F(sys, AUDIO_COUNT)++;
        goto audio_paced;
    }
    if (astate == 2) {
        F(sys, AUDIO_COUNT) = 0;
        F(sys, AUDIO_MODE) = 1;
        goto audio_paced;
    }
    goto timer;

dry: /* the sound buffer ran dry: back to the timer, realigned with now */
    F(sys, AUDIO_MODE) = 0;
    *target -= (u32)((interval - 1 + (u32)tgt - (u32)now) / interval * interval);
    tgt = *target;

timer:
    delta = (s32)((u32)tgt - (u32)now);
    late = 0;
    if (delta > 300000) {
        /* Guard against >100 ms target skew (e.g. long pause or clock jump): resync instead of spinning */
        *target = now;
        delta = 0;
    } else if (delta < -300000) {
        /* More than 100 ms behind (a stretch that could not keep 60 fps, e.g. high-resolution 3D with a fixed
           frameskip): drop the debt instead of running fast until it is paid back, which sped the game up for
           a while after switching to low resolution. Short delays (<100 ms) are still caught up as before. */
        resync_n++;
        resync_ms += (u32)(-delta) / 3000;
        *target = now;
        delta = 0;
        late = 1;
    }
    if (delta > 0) {
        if (is_30fps && work_us > 0 && work_us < 12000) {
            pair30_lent++;
            if (delta > (s32)interval)
                wait_us((u32)(delta - (s32)interval) / 3);
        } else {
            wait_us((u32)delta / 3);
        }
    } else if (delta < (auto_mode && !heavy ? late_hi : late_lim))   /* 22 ms late (DraStic: 3 ms), see section 12 */
        late = 1;
    goto frameskip;

audio_paced:
    delta = (s32)((u32)tgt - (u32)now);
    late = 1;

frameskip:
    too_late = late && skip_type == 2 && skip_value;
    if (skip_type == 0) {
        F(sys, SKIP_NEXT) = 0;
    } else if (skip_type == 1) {
        u8 s = F(sys, SKIPPED);
        F(sys, SKIP_NEXT) = s != 0;
        s++;
        F(sys, SKIPPED) = s;
        if (s == skip_value + 1)
            F(sys, SKIPPED) = 0;
    } else if (skip_type == 2) {
        u8 tog = F(sys, TOGGLE) ^ 1;
        F(sys, TOGGLE) = tog;
        if (*(s32 *)((char *)sys + 0x25ce7c4) < 0) {
            u8 c;
            if (tog)
                return;
            c = F(sys, COUNT2);
            F(sys, COUNT2) = 0;
            if (c > 120) {
                F(sys, SKIP_NEXT) = 0;
                return;
            }
        } else if (F(sys, COUNT2) != 255) {
            F(sys, COUNT2)++;
        }
        heavy_n += heavy;
        if (auto_mode == 2 && steady && !is_30fps && skip_value && *(s32 *)((char *)sys + 0x25ce7c4) >= 0 &&
            !CFG(sys, FAST_FORWARD)) {
            u8 s = !F(sys, SKIPPED);
            steady_n++;
            F(sys, SKIPPED) = s;
            F(sys, SKIP_NEXT) = s;
            return;
        }
        F(sys, SKIP_NEXT) = 0;
        if (!late) {
            F(sys, SKIPPED) = 0;
            return;
        }
        {
            u8 s = F(sys, SKIPPED) + 1;
            F(sys, SKIPPED) = s;
            if (s != skip_value + 1) {
                F(sys, SKIP_NEXT) = 1;
                return;
            }
        }
        /* skipped the most frames allowed in a row: draw this one and realign */
        F(sys, AUDIO_MODE) = 0;
        F(sys, SKIPPED) = 0;
        *target -= (u32)(((u32)(interval - 1 + (u32)delta)) / interval * interval);
    }
}

static void *g_sys;
/* diagnostics for dsfast.log (section 14): emulation time per frame, frames not drawn */
static s64 sync_end_us;
static u32 work_n, work_sum10, work_max, work_hist[5], undrawn_n, work_ms[64];
static u32 sync_count, handoff_sync, ew_woken, ew_left;   /* early wake (copy_mode 3), see dsfast_update_screen_wake */
static void copy_setup_late(void);    /* section 16 */
static int copy_mode;
static u32 us_async, us_sync, us_main_sum10, us_main_max, copy_waits, copy_wait_us;
static int prof_on;                   /* section 17 */
static u32 pf_2d, pf_wait3d, pf_lines;
static u32 pd[2][6], pd_hist[2][64];
static void prof_frame(u32 w, int counted, int drawn_next);
/* the same by kind of scene: many games have some of 60 pictures per second and some of 30 (a long frame and a short one: two
   refreshes for both) */
static u32 md_n[2], md_late[2], md_chg[2], md_sum[2], md_prev;
static void count_work(u32 w)
{
    int p = is_30fps;
    md_n[p]++;
    md_sum[p] += w / 10;
    md_late[p] += p ? w + md_prev > 33500 : w > 16750;
    md_prev = w;
    work_n++;
    work_ms[w / 1000 < 63 ? w / 1000 : 63]++;
    work_sum10 += w / 10;
    if (w > work_max)
        work_max = w;
    work_hist[w < 12000 ? 0 : w < 16700 ? 1 : w < 20000 ? 2 : w < 33300 ? 3 : 4]++;
}

static void nice_follow(void);
static u32 cpu_mhz(void);
static u32 mhz_menu;    /* section 15: the clock seen after the last menu (or load); 0 until one */

/* Asked to close from outside (SIGTERM: the system, a script). The SDL layer closed DraStic right inside the signal
   handler, on the emulation thread and wherever it was: DraStic's recompiled code keeps a register of the game in sp,
   so the kernel sometimes had no valid stack for the handler (crash, automatic state lost), or wrote on the memory of
   the game; and the state was saved in the middle of a block of code. Now the handler has a stack of its own and only
   leaves a note; DraStic closes at the end of the frame. In a menu (no frames) it closes at once, as before. */
extern int sigaction(int sig, const void *act, void *old);
extern int sigaltstack(const void *ss, void *old);
struct sigact { void *h; u32 mask[32]; int flags; void *restorer; };
static void (*term_real)(int);
static volatile int term_want;
static void term_handler(int sig)
{
    if (!term_want && sync_end_us && mono_us() - sync_end_us < 300000)
        term_want = 1;
    else
        term_real(sig);              /* (the SDL layer's handler runs only once) */
}
static void term_setup(void)
{
    static int done;
    static u8 stk[256 * 1024] __attribute__((aligned(16)));
    struct { void *sp; int flags; unsigned long size; } ss = { stk, 0, sizeof stk };
    struct sigact sa;
    if (done)
        return;
    done = 1;
    if (sigaction(15, 0, &sa) != 0 || (u32)sa.h < 2 || sigaltstack(&ss, 0) != 0)
        return;                      /* no handler: leave it as it is */
    term_real = (void (*)(int))sa.h;
    sa.h = (void *)term_handler;
    sa.flags = 0x10000000 | 0x08000000;   /* SA_RESTART | SA_ONSTACK */
    sigaction(15, &sa, 0);
}

static void sm_drop(void);
static u32 thread_us(void);
static u32 cpu_n, cpu_t0;
static u64 cpu_us;            /* processor time of the emulation thread, without what it waits */
static void alt_follow(void *sys);
static void ck_frame(u32 work, int whole, int pair);
static u32 ck_menu(u32 chip);
static void ck_check(void);
void dsfast_system_frame_sync(void *sys)
{
    s64 t = mono_us();
    g_sys = sys;
    term_setup();
    if (term_want) {
        es_stop();
        term_real(15);
    }
    vs_setup();
    nice_follow();
    s64 work_us = sync_end_us ? t - sync_end_us - vid_wait_frame : 0;
    vid_wait_frame = 0;
    int counted = sync_end_us && work_us < 200000;   /* not after a menu or a load */
    copy_setup_late();
    static s64 prev_t;
    if (prev_t && t - prev_t > 200000)   /* a menu or a load, wherever the emulation thread waited for it */
        mhz_menu = ck_menu(cpu_mhz());    /* the menu's CPU value is set in the chip when it closes: one read per menu */
    prev_t = t;
    if (counted) {
        count_work((u32)work_us);
        cpu_us += thread_us() - cpu_t0;
        cpu_n++;
    }
    frame_ready();
    sync_count++;
    if (!(*(u32 *)((char *)sys + 0x857c4) & 1) || work_us >= 200000)
        sm_drop();                   /* low resolution uses the same buffers; after a menu or a load */
    speed_follow(t);
    left_hist = left_hist << 1 | (F(sys, SKIP_NEXT) != 0);
    if (rep_set)
        rep_set = F(sys, SKIP_NEXT) = 0;
    frame_sync(sys, work_us);
    alt_follow(sys);
    ck_frame((u32)work_us, counted && !CFG(sys, FAST_FORWARD), is_30fps);
    /* a picture every second frame, for the most part: now and then only the 2D changes (a text, a map) and there are pictures in
       two or three frames in a row. Without holding right after those the refresh to spare was lost again each time */
    hold_on = (left_hist & 15) == 5 || (left_hist & 15) == 10 || (hold_mode == 2 && __builtin_popcount(left_hist) >= 11);
    if (F(sys, SKIP_NEXT))
        undrawn_n++;
    if (prof_on)
        prof_frame((u32)work_us, counted, !F(sys, SKIP_NEXT));
    sync_end_us = mono_us();
    cpu_t0 = thread_us();
}

/* ------------------------------------------------------------------ 2. page flip */

#define FBIOGET_VSCREENINFO 0x4600
#define FBIOPUT_VSCREENINFO 0x4601
#define FBIOPAN_DISPLAY     0x4606
static u32 page_h;                  /* screen height: 480 (Mini Plus, v2/v3) or 560 (Mini v4, Flip) */

extern char *getenv(const char *name);
struct fbvar { u32 xres, yres, xres_virtual, yres_virtual, xoffset, yoffset; u32 rest[34]; };

static int (*real_ioctl)(int, unsigned long, void *);
static int flip_state;            /* 0 not set up, 1 on, -1 off (plain flips) */
static pmutex_t fmtx;
static pcond_t fcond;
static int pending = -1, ffd;
static u32 orig_yres_virtual;
static struct fbvar fvar;
static u32 flip_xres, flip_n, flip_waits, vsync_n, flip_wait_us, flip_hist[4], flip_ref[6], flip_chg;
static long start_sec;

static void measure_vsync(void)
{
    static s64 last;
    static u32 n, sum;
    s64 t = mono_us();
    u32 d = (u32)(t - last);
    last = t;
    if (d < 200000)                      /* flip intervals for dsfast.log, not across menus */
        {
            static u32 before;
            u32 k = (d + 8380) / 16760;      /* refreshes this picture stayed */
            flip_hist[d < 14000 ? 0 : d < 19500 ? 1 : d < 36000 ? 2 : 3]++;
            flip_ref[k < 5 ? k : 5]++;
            flip_chg += k != before;
            md_chg[is_30fps] += k != before;
            before = k;
        }
    /* a game at 30 or 20 frames a second (or a fixed frameskip) never has two flips one refresh apart: without these
       the refresh was not known, and the game went at 60 Hz on a panel of 59.67, a refresh lost or gained every 3 s */
    if (d > 31000 && d < 36500)
        d /= 2;
    else if (d > 47500 && d < 53500)
        d /= 3;
    if (d < 14000 || d > 19500)          /* one refresh */
        return;
    vsync_n++;
    if (n < 120) {                       /* first estimate: plain average */
        sum += d;
        if (++n == 120)
            vsync_q8 = (sum << 8) / 120;
        return;
    }
    vsync_q8 += (s32)((d << 8) - vsync_q8) / 64;
}

/* Amiga500 (RedOnion, PR #10) saw the screen stay black once with the game running and MENU dead: if a flip never came
   back from the driver, everybody waited for it with no time limit. Now nobody waits more than FLIP_LIMIT: the pictures
   that arrive meanwhile are dropped (the game goes on, MENU works, the state is saved) and another thread tries the flip
   again, twice at most. */
#define FLIP_LIMIT 400000
extern int pthread_condattr_init(void *a);
extern int pthread_condattr_setclock(void *a, int clk);
extern int pthread_cond_init(pcond_t *c, const void *a);
extern int pthread_cond_timedwait(pcond_t *c, pmutex_t *m, const struct timespec *ts);
static volatile int flip_gen, flip_stop;
static int flip_stuck;
static u32 flip_stuck_n, flip_drop_n;
static int copy_mode;
static volatile u32 hand_frame;      /* the frame of the picture the video thread has in hand */
static u32 pic_frame, shown_frame, hold_n;   /* the frame each picture is of (set by the hand-over, from pic_drawn) */
static void *flip_thread(void *p)
{
    int gen = (int)(long)p;
    struct fbvar v = fvar;
    for (;;) {
        pthread_mutex_lock(&fmtx);
        while (pending < 0 && gen == flip_gen)
            pthread_cond_wait(&fcond, &fmtx);
        if (gen != flip_gen) {
            pthread_mutex_unlock(&fmtx);
            return 0;
        }
        {
            /* Even rhythm where a picture lasts 2 frames (hold_on): it stays on the screen as many refreshes as frames went
               by in the game. A picture that comes one refresh early, after one that was late, waits for its turn: from
               then on there is a refresh to spare, and a frame that takes too long is not seen any more. */
            u32 d = pic_frame - shown_frame, per = vsync_q8 >> 8;
            shown_frame = pic_frame;
            if (hold_on && hold_mode && per > 15000 && (d == 2 || d == 3)) {
                u32 on = (u32)(mono_us() - vs_last) / per + 1;       /* if it is flipped now */
                s32 left = (s32)(on * per) - (s32)(u32)(mono_us() - vs_last);     /* until the next refresh */
                if (on + 1 == d && hold_mode == 2 && left < 700) {
                    /* so near that the page again might miss it and wait for the one after: let it go by, and flip */
                    s64 to = mono_us() + left + 300;
                    pthread_mutex_unlock(&fmtx);
                    while (mono_us() < to)
                        ;
                    pthread_mutex_lock(&fmtx);
                    hold_n++;
                    if (gen != flip_gen) {
                        pthread_mutex_unlock(&fmtx);
                        return 0;
                    }
                } else if (on + 1 == d) {
                    vs_inflight = 1;
                    pthread_mutex_unlock(&fmtx);
                    real_ioctl(ffd, FBIOPAN_DISPLAY, &v);            /* the same page again: returns at the vsync */
                    vs_inflight = 0;
                    vs_refresh(mono_us());
                    pthread_mutex_lock(&fmtx);
                    hold_n++;
                    if (gen != flip_gen) {
                        pthread_mutex_unlock(&fmtx);
                        return 0;
                    }
                }
            }
        }
        v.yoffset = (u32)pending;
        vs_inflight = 1;
        pthread_mutex_unlock(&fmtx);
        real_ioctl(ffd, FBIOPAN_DISPLAY, &v); /* returns at the vsync */
        pthread_mutex_lock(&fmtx);
        if (gen != flip_gen) {          /* came back after all, but another thread has taken over */
            pthread_mutex_unlock(&fmtx);
            return 0;
        }
        pthread_mutex_unlock(&fmtx);
        vs_inflight = 0;
        vs_refresh(mono_us());
        measure_vsync();
        pthread_mutex_lock(&fmtx);
        pending = -1;
        flip_stuck = 0;
        pthread_cond_broadcast(&fcond);
        pthread_mutex_unlock(&fmtx);
    }
    return 0;
}

/* waits, with fmtx held, for the flip in course; 0: it did not come back in time */
static int flip_wait(void)
{
    struct timespec ts;
    unsigned long th;
    if (pending < 0)
        return 1;
    if (flip_stuck)
        return 0;
    clock_gettime(1, &ts);
    ts.tv_nsec += FLIP_LIMIT * 1000;
    if (ts.tv_nsec >= 1000000000) {
        ts.tv_nsec -= 1000000000;
        ts.tv_sec++;
    }
    while (pending >= 0)
        if (pthread_cond_timedwait(&fcond, &fmtx, &ts) == 110 && pending >= 0) {      /* ETIMEDOUT */
            flip_stuck_n++;
            if (flip_gen < 2 && !flip_stop && !pthread_create(&th, 0, flip_thread, (void *)(long)(flip_gen + 1))) {
                flip_gen++;             /* the new thread finds 'pending' and tries again */
                pthread_cond_broadcast(&fcond);
            } else
                flip_stuck = 1;         /* do not wait again until it comes back */
            return 0;
        }
    return 1;
}

static void flip_setup(int fd)
{
    int attr[4];
    struct fbvar cur;
    unsigned long th;
    flip_state = -1;
    if (real_ioctl(fd, FBIOGET_VSCREENINFO, &cur))
        return;
    page_h = cur.yres;
    flip_xres = cur.xres;
    /* 640x480 (Mini Plus, v2/v3) and 752x560 (Mini v4, Flip, set by the launcher) */
    if (cur.yres != 480 && cur.yres != 560)
        return;
    if (getenv("DSFAST_PLAINFLIP"))   /* for comparisons: keep the SDL layer's own flip */
        return;
    orig_yres_virtual = cur.yres_virtual;
    if (cur.yres_virtual < 3 * page_h) {
        cur.yres_virtual = 3 * page_h;
        if (real_ioctl(fd, FBIOPUT_VSCREENINFO, &cur))
            return;
        real_ioctl(fd, FBIOGET_VSCREENINFO, &cur);
        if (cur.yres_virtual < 3 * page_h)
            return;
    }
    fvar = cur;
    ffd = fd;
    if (getenv("DSFAST_HOLD"))
        hold_mode = getenv("DSFAST_HOLD")[0] - '0';
    pthread_condattr_init(attr);
    pthread_condattr_setclock(attr, 1);     /* CLOCK_MONOTONIC, for flip_wait */
    pthread_cond_init(&fcond, attr);
    if (pthread_create(&th, 0, flip_thread, 0))
        return;
    flip_state = 1;
}

int ioctl(int fd, unsigned long req, void *arg)
{
    struct fbvar *v = (struct fbvar *)arg;
    u32 page;
    if (!real_ioctl)
        real_ioctl = (int (*)(int, unsigned long, void *))dlsym(RTLD_NEXT, "ioctl");
    if (req != FBIOPAN_DISPLAY || !active)
        return real_ioctl(fd, req, arg);
    if (!flip_state)
        flip_setup(fd);
    flip_n++;
    if (flip_state != 1) {
        /* plain flip (returns at the vsync): still measure the panel, so the limiter follows it (4) */
        int r = real_ioctl(fd, req, arg);
        measure_vsync();
        return r;
    }
    page = v->yoffset / page_h;
    pthread_mutex_lock(&fmtx);
    if (pending >= 0) {                /* the previous flip has not reached the screen yet */
        s64 t0 = mono_us();
        int ok = flip_wait();
        flip_waits++;
        flip_wait_us += (u32)(mono_us() - t0);
        if (!ok) {                     /* this picture is dropped: the next one goes to the same page */
            flip_drop_n++;
            pthread_mutex_unlock(&fmtx);
            v->yoffset ^= page_h;
            return 0;
        }
    }
    pending = (int)(page * page_h);
    pic_frame = copy_mode == 3 ? hand_frame : pic_drawn;     /* (by now the lines of the next one may be under way) */
    pthread_cond_broadcast(&fcond);
    pthread_mutex_unlock(&fmtx);
    /* the SDL layer does yoffset ^= height after this call: make that land on the next of the 3 pages */
    v->yoffset = (((page + 1) % 3) * page_h) ^ page_h;
    return 0;
}

/* ------------------------------------------------------------------ 14. Blur remembered, and a short log
   The SDL layer's Blur/Pixel choice (MENU+B, its variable down_scale: 0 = Blur) lives only in memory and starts
   as Pixel every time. It is kept in config/.dsfast_blur (exists = Blur) and set again at start.
   On exit, dsfast.log (next to launch.sh) gets one block: screen mode, flip mode, measured panel refresh,
   frames per second, so that players on other models can send it with a report. */
/* libc's stdio, under other names (no headers here) */
extern void *log_fopen(const char *path, const char *mode) __asm__("fopen");
extern int log_printf(void *f, const char *fmt, ...) __asm__("fprintf");
extern int log_fclose(void *f) __asm__("fclose");
extern int unlink(const char *path);
extern int access(const char *path, int mode);
#define BLUR_FILE "config/.dsfast_blur"
static int *sdl_down_scale;

static void blur_setup(void)
{
    int *(*get_ds)(void) = (int *(*)(void))dlsym((void *)0, "mmiyoo_get_down_scale");
    if (get_ds) {
        sdl_down_scale = get_ds();
    } else {
        u8 *init = (u8 *)dlsym((void *)0, "SDL_Init");
        /* fallback for stock libSDL2 v1.8 build (same check as in hide_setup) */
        if (!init || *(u32 *)(init - 0x35470 + 0xe6178) != 0xe92d4ff0u)
            return;
        sdl_down_scale = (int *)(init - 0x35470 + 0x122f38);
    }
    if (*sdl_down_scale != 0 && *sdl_down_scale != 1) {   /* not the variable we expect */
        sdl_down_scale = 0;
        return;
    }
    if (access(BLUR_FILE, 0) == 0)
        *sdl_down_scale = 0;
}

/* the CPU clock as the chip runs it (OnionOS's cpuclock programs the PLL directly; cpufreq does not see it) */
extern int open(const char *path, int flags, ...);
extern int close(int fd);
extern void *mmap(void *addr, unsigned long len, int prot, int flags, int fd, long off);
extern int munmap(void *addr, unsigned long len);
extern int log_scanf(void *f, const char *fmt, ...) __asm__("fscanf");
static u32 cpu_mhz(void)
{
    int fd = open("/dev/mem", 2 | 0x101000);   /* O_RDWR | O_SYNC */
    volatile u32 *r;
    u32 lpf, pd, mhz = 0;
    if (fd < 0)
        return 0;
    r = (volatile u32 *)mmap(0, 4096, 1, 1, fd, 0x1f206000);   /* PROT_READ, MAP_SHARED: the CPU PLL */
    close(fd);
    if (r == (volatile u32 *)-1)
        return 0;
    lpf = (r[0x548 / 4] & 0xffff) | (r[0x54c / 4] & 0xffff) << 16;
    pd = (r[0x464 / 4] & 0xffff) + 1;
    if (lpf >> 6)
        mhz = 226492416u / (lpf >> 6) / 2 / pd;   /* 432 MHz * 2^19 / lpf * 2 * 16 / pd */
    munmap((void *)r, 4096);
    return mhz;
}
static u32 mhz_start;
#include "clock.h"

/* Settings of the SDL layer's menu that it does not save itself (section 15): the CPU clock chosen in its menu
   (set in the chip, read back here) and the screen the stylus is on (nds.pen.pos, MENU+UP/DOWN in stylus mode;
   read from settings.json at start, never written back). launch.sh applies the two files at the next start. */
#define CPU_FILE "config/.dsfast_cpuclock"
#define TOUCH_FILE "config/.dsfast_touchpad"
static int *sdl_nds;             /* libSDL2 v1.8 'nds' struct (section 8) */
static int *sdl_pen_pos, sdl_ours;
static void settings_save(void)
{
    /* the clock read right after the last menu, not at exit: something else (a script closing, the system) may
       change the chip's clock while DraStic exits, and that must not become the player's choice */
    u32 now = mhz_menu ? mhz_menu : mhz_start;
    if (mhz_start && now >= 400 && now <= 2400 && (now > mhz_start + 25 || now + 25 < mhz_start)) {
        void *f = log_fopen(CPU_FILE, "w");
        if (f) {
            log_printf(f, "%u\n", (now + 25) / 50 * 50);   /* the menu moves in steps of 50 MHz */
            log_fclose(f);
        }
    }
    /* our SDL layer gives the address; in the original one nds.pen.xv, at +0x6f4, holds the X speed (between 10000 and 300000
       in the menu): sanity check of the offsets */
    if (!sdl_pen_pos && sdl_nds && !sdl_ours && sdl_nds[0x6f4 / 4] >= 1000 && sdl_nds[0x6f4 / 4] <= 1000000)
        sdl_pen_pos = &sdl_nds[0x704 / 4];
    if (sdl_pen_pos && (*sdl_pen_pos == 0 || *sdl_pen_pos == 1)) {
        void *f = log_fopen(TOUCH_FILE, "w");
        if (f) {
            log_printf(f, "%d\n", *sdl_pen_pos);
            log_fclose(f);
        }
    }
}

static void ar_write(void *f);
static void st_write(void *f);
static void hid_write(void *f);
/* 22. (keep2d.h) */
static int k2_mode = 1, k2_y = -1, k2_chk;
static u32 k2_frames, k2_kept, k2_new, k2_used, k2_left, k2_cmp, k2_bad, k2_badst, k2_why[8], k2_tot;
static int k2_no(int w) { k2_why[w]++; return 0; }
static void k2_keep(int kind);
static u32 k2_nfree, k2_nline, k2_ngap;
/* 20. (line2x.h) */
static int l2x_mode = 1;
static int k2_t2ok;
extern u32 l2x_ntr_log(void) __attribute__((visibility("hidden"))), l2x_nfx_log(void) __attribute__((visibility("hidden")));
static u32 l2x_skip, l2x_full, l2x_mix, l2x_fall, l2x_other, l2x_chk, l2x_bad, l2x_ncap, l2x_cbad, l2x_why[8];
static void sm_write(void *f);
static void a9_write(void *f);
static void a9_follow(void *sys, int made);
static u32 f3d_lit_n, f3d_usual_n, lit_chk, lit_bad, lit_px, hand_n, hand_chk, hand_bad;
static void write_log(void)
{
    void *f = log_fopen("dsfast.log", "w");
    struct timespec ts;
    u32 q = vsync_q8, hz100 = q >= 10 ? 2560000000u / (q / 10) : 0, secs, fps10;
    if (!f)
        return;
    clock_gettime(1, &ts);
    secs = (u32)(ts.tv_sec - start_sec);
    fps10 = secs ? frames_n * 10 / secs : 0;
    log_printf(f, "libdsfast 1.1.1\n");
    log_printf(f, "screen: %ux%u, pages: %s\n", flip_xres, page_h, flip_state == 1 ? "3 (flip without blocking)" :
            flip_state == -1 ? "2 (plain flip)" : "not set up");
    log_printf(f, "panel refresh: %u.%02u Hz (%u vsyncs measured)\n", hz100 / 100, hz100 % 100, vsync_n);
    log_printf(f, "time: %u s, frames emulated: %u (%u.%u per s), screen flips: %u\n", secs, frames_n,
            fps10 / 10, fps10 % 10, flip_n);
    log_printf(f, "flips that waited for the previous one: %u (%u ms in all)\n", flip_waits, flip_wait_us / 1000);
    log_printf(f, "blur: %s\n", !sdl_down_scale ? "unknown" : *sdl_down_scale ? "off (Pixel)" : "on");
    {
        int model = 0;
        void *m = log_fopen("/tmp/deviceModel", "r");
        if (m) {
            log_scanf(m, "%d", &model);
            log_fclose(m);
        }
        log_printf(f, "device model: %d, CPU clock: %u MHz at start, %u MHz at exit, %s MHz asked by launch.sh\n", model, mhz_start,
               cpu_mhz(), getenv("DSFAST_MHZ_ASKED") ? getenv("DSFAST_MHZ_ASKED") : "no clock");
    }
    if (work_n) {
        u32 avg100 = work_sum10 / work_n * 10 / 100;   /* in 0.1 ms */
        log_printf(f, "emulation per frame: average %u.%u ms, worst %u.%u ms\n", avg100 / 10, avg100 % 10,
                   work_max / 1000, work_max / 100 % 10);
        if (cpu_n)
            log_printf(f, "  of them on the processor (the rest is waiting): %u us\n", (u32)(cpu_us >> 4) / cpu_n * 16);
        log_printf(f, "frames by emulation time: <12 ms %u, 12-16.7 ms %u, 16.7-20 ms %u, 20-33 ms %u, >33 ms %u\n",
                   work_hist[0], work_hist[1], work_hist[2], work_hist[3], work_hist[4]);
    }
    ar_write(f);
    st_write(f);
    hid_write(f);
    ck_write(f);
    sm_write(f);
    a9_write(f);
    if (k2_mode && k2_frames)
        log_printf(f, "2D kept while it does not change: mode %d, %u frames, kept again %u, changed %u, left out: mode %u, layers %u, sprites %u, sprite tiles %u, parts %u, capture %u; lines from it %u, drawn by DraStic %u; %u KB looked at per frame; compared %u, different %u, engine different %u\n",
                   k2_mode, k2_frames, k2_kept, k2_new, k2_why[1], k2_why[2], k2_why[3], k2_why[4], k2_why[5], k2_why[6], k2_used, k2_left,
                   k2_tot / k2_frames, k2_cmp, k2_bad, k2_badst);
    if (l2x_full | l2x_mix | l2x_fall | l2x_other) {
        log_printf(f, "  lines drawn by groups: %u, groups without 2D %u, lines with a hole in the 3D %u\n", k2_nline, k2_nfree, k2_ngap);
    log_printf(f, "high-res lines put together once: mode %d, all 3D %u, 3D and 2D %u; left to DraStic: translucent 3D %u, other %u; checked %u, different %u; captured too %u, different %u\n",
                   l2x_mode, l2x_full, l2x_mix, l2x_fall, l2x_other, l2x_chk, l2x_bad, l2x_ncap, l2x_cbad);
        log_printf(f, "  lines with translucent 3D put together here: %u, with blending %u\n", l2x_ntr_log(), l2x_nfx_log());
        log_printf(f, "high-res lines left out because of: engine %u, scroll %u, bitmap %u, effects %u, brightness %u, capture %u, state %u\n",
                   l2x_why[1], l2x_why[2], l2x_why[3], l2x_why[4], l2x_why[5], l2x_why[6], l2x_why[7]);
    }
    if (split_n)
        log_printf(f, "video memory mapped again: %u pages in %u calls, %u of them in parts\n", vrj_pages, vrj_calls, vrj_split);
    log_printf(f, "sound: %u ms still to be played on average before each write; ran dry %u times, %u ms in all, longest %u ms; made longer %u times (%u ms), shorter %u times (%u ms), writes left out %u\n",
               s_calls ? s_lev_sum / s_calls * 160 / 441 : 0, s_dry_n, s_dry_us / 1000, s_dry_max / 1000, s_more_n, s_more * 10 / 441, s_less_n, s_less * 10 / 441, s_skip_n);
    log_printf(f, "speed of the game, by quarter of a second: <85%% %u, 85-92%% %u, 92-97%% %u, 97-103%% %u, 103-108%% %u, >108%% %u; lowest %u.%u%%; average change from one to the next %u.%u%%\n",
               spd_hist[0], spd_hist[1], spd_hist[2], spd_hist[3], spd_hist[4], spd_hist[5], spd_min / 10, spd_min % 10,
               spd_n ? spd_chg / spd_n / 10 : 0, spd_n ? spd_chg / spd_n % 10 : 0);
    if (es_n || es_mode4) log_printf(f, "3D started at line 192: %u pictures, %u of them done again at line 215 (left out %u); %u us ahead; compared %u, different %u%s\n", es_n, es_bad, es_late, es_n > es_bad ? es_gain / (es_n - es_bad) : 0, es_ncmp, es_ndif, es_txt);
    if (es_n) { u32 i; log_printf(f, "3D started, registers changed:"); for (i = 0; i < 56; i++) if (es_why[i]) log_printf(f, " %u:%u", i, es_why[i]); log_printf(f, "\n"); }
    log_printf(f, "geometry on the other core: %u of %u frames, %u batches, turned off %u times; per frame then: work %u us, waited for %u us\n",
               gt_on_n, gt_frames, gt_batches, gt_offs, gt_windows ? gt_work_sum / gt_windows : 0, gt_windows ? gt_wait_sum / gt_windows : 0);
    log_printf(f, "3D drawing: %u us of CPU per picture drawn, both cores\n", split_n ? bins_us / split_n : 0);
    log_printf(f, "polygons with a light, opaque: %u in their own functions, %u others by the usual ones; checked %u, different %u (%u pixels)\n", f3d_lit_n, f3d_usual_n, lit_chk, lit_bad, lit_px);
    log_printf(f, "polygons with their rows by hand: %u, checked %u, different %u\n", hand_n, hand_chk, hand_bad);
    if (flip_stuck_n)
        log_printf(f, "flips that did not come back from the driver in time: %u, pictures dropped meanwhile: %u, threads %u\n", flip_stuck_n, flip_drop_n, (u32)flip_gen + 1);
    log_printf(f, "3D split over both cores: %u of %u 3D frames\n", split_on, split_n);
        log_printf(f, "vertex lighting (NEON): mode %d%s, checked %u calls %u vertices, differing calls %u vertices %u\n",
                   gl_mode, gl_mode < 0 ? " (DraStic code differs: off)" : "", gl_calls, gl_verts, gl_bad, gl_badv);
    if (vs_mode)
        log_printf(f, "vsync wake: waits %u, woken at the target by a flip %u, slept and spun %u\n",
                   vs_waits, vs_woke, vs_spun);
    log_printf(f, "3D on both screens: turns missed %u times, frames put right at the start of a row %u\n", alt_breaks, alt_again);
    log_printf(f, "wait for the next frame: slept %u ms (%u times until a tick, late %u), looking at the clock %u ms\n",
               tick_slept10 / 100, tick_n, tick_bad, tick_spun10 / 100);
    if (work_n) {
        /* percentiles from the 1 ms histogram: the frame time that p% of the frames stay under */
        static const u32 pc[4] = { 500, 900, 990, 999 };   /* per mille */
        u32 v[4], i, k, acc;
        for (i = 0; i < 4; i++) {
            u32 need = work_n / 1000 * pc[i] + work_n % 1000 * pc[i] / 1000;
            for (k = 0, acc = 0; k < 63 && acc + work_ms[k] < need; k++)
                acc += work_ms[k];
            v[i] = k + 1;
        }
        log_printf(f, "emulation per frame, percentiles (ms, upper bound): p50 %u, p90 %u, p99 %u, p99.9 %u\n",
                   v[0], v[1], v[2], v[3]);
    }
    log_printf(f, "screen copy (sdl_update_screen): %s, on core 1 %u, on the emulation thread %u\n",
               copy_mode == 1 ? "on core 1" : copy_mode == 2 ? "kept on the emulation thread" :
               copy_mode == 3 ? "zero-copy SDL, video thread woken at hand-off" :
               copy_mode == 4 ? "zero-copy SDL, early wake off" : "not hooked",
               us_async, us_sync);
    if (us_async + us_sync)
        log_printf(f, "  time on the emulation thread: average %u us, worst %u us; waits for the copy: %u (%u ms)\n",
                   us_main_sum10 / (us_async + us_sync) * 10, us_main_max, copy_waits, copy_wait_us / 1000);
    if (copy_mode == 3)
        log_printf(f, "  video thread woken at the hand-off: %u, left to the end of the frame (frame before skipped): %u\n",
                   ew_woken, ew_left);
    log_printf(f, "frames not drawn (frameskip): %u\n", undrawn_n);
    log_printf(f, "fell over 100 ms behind (caught up at once instead of running fast): %u times, %u ms in all\n", resync_n, resync_ms);
    log_printf(f, "30-fps pair pacing: %s, light frames that lent their wait: %u\n", no_pair30 ? "off" : "on", pair30_lent);
    if (prof_on) {
        int k;
        for (k = 1; k >= 0; k--) {
            u32 *p = pd[k], n = p[0] ? p[0] : 1, i, acc, v[3];
            static const u32 pc[3] = { 500, 900, 990 };
            for (i = 0; i < 3; i++) {
                u32 need = p[0] / 1000 * pc[i] + p[0] % 1000 * pc[i] / 1000, j;
                for (j = 0, acc = 0; j < 63 && acc + pd_hist[k][j] < need; j++)
                    acc += pd_hist[k][j];
                v[i] = j + 1;
            }
            log_printf(f, "PROF frames %s: %u, per frame (ms x10): emulation %u (p50 %u p90 %u p99 %u ms), 2D lines %u "
                       "(%u lines), waits for 3D %u, 3D work all threads %u\n", k ? "drawn" : "skipped", p[0],
                       p[1] / n * 10 / 100, v[0], v[1], v[2], p[2] / n * 10 / 100, p[5] / n, p[3] / n * 10 / 100,
                       p[4] / n * 10 / 100);
        }
    }
    log_printf(f, "frames that waited for room on their way to the screen: %u (%u ms in all)\n", vid_waits, vid_wait_us / 1000);
    log_printf(f, "time between screen flips: <14 ms %u, 1 refresh %u, 2 refreshes %u, more %u\n",
               flip_hist[0], flip_hist[1], flip_hist[2], flip_hist[3]);
    log_printf(f, "refreshes each picture stayed: 1 %u, 2 %u, 3 %u, 4 %u, more %u; changes of rhythm %u\n",
               flip_ref[1], flip_ref[2], flip_ref[3], flip_ref[4], flip_ref[5], flip_chg);
    for (u32 i = 0; i < 2; i++)
        if (md_n[i])
            log_printf(f, "scenes of %s: frames %u, average %u us, over the time %u, changes of rhythm %u\n", i ? "30" : "60", md_n[i], md_sum[i] / md_n[i] * 10, md_late[i], md_chg[i]);
    log_printf(f, "3D for the hidden screen left out (3D on both screens): %u frames; pictures left out because late: %u; 3D waited for a frame later: %u; in pairs (30 or 20 fps) %u, wrong guess %u; same picture as before, left on the screen %u; pictures held one refresh %u; 3D of 2 frames ago %u; banks of textures taken away while they were converted: %u, waited %u us; engine B moved to the other core %u times\n", alt_off_n, alt_late_n, ov_n, pr_n, pr_miss, rep_n, hold_n, tri_n, tex_n, tex_us, eb_n);
    if (f3d_chk_on)
        log_printf(f, "new kinds checked (calls, different words): no texture %u %u, one depth %u %u, toon 0e %u %u, 0a %u %u, 0f %u %u, 0b %u %u, shadow marks %u %u, drawn %u %u\n",
                   f3d_xn[0], f3d_xbad[0], f3d_xn[1], f3d_xbad[1], f3d_xn[2], f3d_xbad[2], f3d_xn[3], f3d_xbad[3], f3d_xn[4], f3d_xbad[4], f3d_xn[5], f3d_xbad[5], f3d_xn[6], f3d_xbad[6], f3d_xn[7], f3d_xbad[7]);
    log_printf(f, "automatic frameskip: mode %d, frames with load %u, left out evenly %u\n", auto_mode, heavy_n, steady_n);
    log_fclose(f);
}

static void f3d_write(void);
__attribute__((destructor)) static void dsfast_end(void)
{
    if (!active)
        return;
    if (sdl_down_scale) {
        if (*sdl_down_scale == 0) {
            void *f = log_fopen(BLUR_FILE, "w");
            if (f)
                log_fclose(f);
        } else
            unlink(BLUR_FILE);
    }
    settings_save();
    write_log();
    f3d_write();
    if (flip_state != 1)
        return;
    pthread_mutex_lock(&fmtx);
    flip_stop = 1;                     /* no new tries from here */
    if (!flip_wait()) {                /* the driver holds a flip: another one could stay there too */
        pthread_mutex_unlock(&fmtx);
        return;
    }
    pthread_mutex_unlock(&fmtx);
    fvar.yoffset = 0;
    real_ioctl(ffd, FBIOPAN_DISPLAY, &fvar);
    if (orig_yres_virtual && orig_yres_virtual < fvar.yres_virtual) {
        fvar.yres_virtual = orig_yres_virtual;
        real_ioctl(ffd, FBIOPUT_VSCREENINFO, &fvar);
    }
}

/* ------------------------------------------------------------------ setup */

static void flush_icache(void *start, void *end)
{
    register long r0 __asm__("r0") = (long)start;
    register long r1 __asm__("r1") = (long)end;
    register long r2 __asm__("r2") = 0;
    register long r7 __asm__("r7") = 0xf0002; /* ARM cacheflush */
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
}

/* overwrite the start of a DraStic function with "ldr pc, [pc, #-4]; .word new_function" */
static void patch(u32 at, void *to)
{
    u32 *p = (u32 *)at;
    mprotect((void *)(at & ~4095u), 8192, 7);
    p[0] = 0xe51ff004;
    p[1] = (u32)to;
    flush_icache(p, p + 2);
}

/* ------------------------------------------------------------------ 6. thread placement */

static long sys3(long nr, long a, long b, long c)
{
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = nr;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}
static void set_core(unsigned long mask) { sys3(241, 0, sizeof(mask), (long)&mask); } /* sched_setaffinity */
#define CORE0 1ul
#define CORE1 2ul
#define FN_VIDEO_RENDER_THREAD 0x080287e0u     /* 2D, hands over to the emulation and waits */
#define FN_VIDEO_3D_RENDER_THREAD 0x080782dcu  /* 3D helper threads (initialize_video_3d always makes 3) */
static int helpers_seen;
static int use_nice = 1;
/* PR 7 priorities (flip -8, Main -5, Engine B -5, first 3D helper +5) help only in high resolution, where they
   keep the 3D split on and the hidden-screen skip fed; at 1x they made the split latch on twice as often and cost
   0.3 ms per frame (MKDS). So each thread's tid is kept and nice_follow() switches between them and 0 (Beta 4)
   whenever high-resolution 3D is turned on or off. */
static int nice_tid[4];                 /* 0 Main, 1 Engine B, 2 flip, 3 first 3D helper */
static signed char nice_hi[4] = { -5, -5, -8, 5 };   /* the helper: -6 with section 18 on */
static int nice_state = -1;
/* The two screens are drawn at the same time, one by the emulation and one by DraStic's 2D thread (engine B). In high
   resolution core 1 is full of 3D and the hidden screen is not drawn; in low resolution core 1 has time to spare and both
   screens are in sight: there engine B goes to core 1, unless the 3D is still being drawn when the lines begin, in most
   frames (Mario Kart DS). TEST: DSFAST_EBC=0 always on core 0 */
static int eb_core1 = 1, eb_at;
static u32 eb_hist = 0xffff;            /* 1: the 3D was at work when the lines began */
static void eb_follow(int hi)
{
    u32 x = eb_hist & 0xffff, c = 0;
    int to;
    for (; x; x &= x - 1)
        c++;
    to = !hi && eb_core1 && c <= (eb_at ? 9 : 3);
    if (to != eb_at && nice_tid[1]) {
        unsigned long m = to ? CORE1 : CORE0;
        eb_at = to;
        sys3(241, nice_tid[1], sizeof m, (long)&m);         /* sched_setaffinity */
        sys3(97, 0, nice_tid[1], hi || to ? -5 : 0);
        eb_n++;
    }
}
static void nice_apply(int hi)
{
    int i;
    nice_state = hi;
    for (i = 0; i < 4; i++)
        if (nice_tid[i])
            sys3(97, 0, nice_tid[i], hi || (i == 1 && eb_at) ? nice_hi[i] : 0);   /* setpriority(PRIO_PROCESS, tid, n) */
}
static void nice_follow(void)
{
    int hi;
    if (!use_nice)
        return;
    hi = *(u8 *)(0x0aee952cu + 0x19) || *(u8 *)(0x0aee952cu + 28 + 0x19);
    if (hi != nice_state)
        nice_apply(hi);
    eb_follow(hi);
}
struct tramp { void *(*fn)(void *); void *arg; unsigned long mask; int nice; int role; };
extern void *malloc(unsigned int n);
extern void free(void *p);
static void *tramp_run(void *p)
{
    struct tramp t = *(struct tramp *)p;
    free(p);
    set_core(t.mask);
    /* Main sets -5 before spawning threads, which clone() inherits; reset each child
     * explicitly so flip (-8) > Main (-5) == Engine B (-5) > w0 (+5), and others stay at 0. */
    if (t.role >= 0) {
        nice_tid[t.role] = (int)sys3(224, 0, 0, 0);   /* gettid */
        if (use_nice)
            sys3(97, 0, 0, nice_state > 0 ? nice_hi[t.role] : 0);
    } else if (use_nice)
        sys3(97, 0, 0, 0);   /* clone() inherits Main's nice (-5 in high resolution): others stay at 0 */
    return t.fn(t.arg);
}
int pthread_create(unsigned long *th, void *attr, void *(*fn)(void *), void *arg)
{
    static int (*real)(unsigned long *, void *, void *(*)(void *), void *);
    u32 a = (u32)fn;
    unsigned long mask = CORE1;   /* 3D (video_3d_run_thread, video_3d_render_thread), SDL audio and video... */
    int nice = 0, role = -1;
    struct tramp *t;
    if (!real)
        real = (int (*)(unsigned long *, void *, void *(*)(void *), void *))dlsym(RTLD_NEXT, "pthread_create");
    if (a == FN_VIDEO_RENDER_THREAD) {
        mask = CORE0;
        nice = -5;                /* match Main (-5) so Engine B 2D never stalls behind Main */
        role = 1;
    }
    if (fn == flip_thread) {
        mask = CORE0;
        nice = -8;                /* never miss a vsync pan behind Main/2D */
        role = 2;
    }
    if (a == FN_VIDEO_3D_RENDER_THREAD && helpers_seen++ == 0) {
        mask = CORE0;             /* 11. the first 3D helper (bins 1, 4, 7...) runs next to the emulation */
        nice = 5;                 /* idle-fill on core 0: never preempt flip (-8), Main (-5), or Engine B (-5) */
        role = 3;
    }
    if (!active || !(t = (struct tramp *)malloc(sizeof(*t))))
        return real(th, attr, fn, arg);
    t->fn = fn;
    t->arg = arg;
    t->mask = mask;
    t->nice = nice;
    t->role = role;
    return real(th, attr, tramp_run, t);
}

/* ------------------------------------------------------------------ 16. screen copy off the emulation thread
   The SDL layer's sdl_update_screen (DraStic's update_screen, detoured to it) runs on the emulation thread at
   the end of every frame: it flushes the CPU cache of DraStic's two screens, has the 2D accelerator copy them
   to the buffer its video thread reads, and waits for the copy. Here a thread on core 1 makes that call; the
   emulation goes on at once and waits for the copy only if it starts drawing the next frame (render_scanline)
   or ends it before the copy is done. Not in high resolution (512x384) nor while a menu is open (no frame for
   100 ms): there the call stays where it was. DSFAST_SYNCCOPY=1 keeps it there always (for comparisons). */
#define SDL_UPDATE_SCREEN 0xe7490u          /* sdl_update_screen in libSDL2 v1.8, from SDL_Init at 0x35470 */
#define FN_UPDATE_SCREEN 0x080a83c0u        /* DraStic's update_screen: ldr pc, [pc, #-4] + address (detour) */
static u8 *sdl_base;
static void (*orig_update_screen)(void);
static volatile int copy_busy;
static int copy_mode;                        /* 0 not set up, 1 on core 1, 2 kept on the emulation thread,
                                                3 rebuilt libSDL2: video thread woken at the hand-off, 4 same, off */
static u32 us_async, us_sync, us_main_sum10, us_main_max, copy_waits, copy_wait_us;
static void copy_wait(void)
{
    s64 t;
    if (!copy_busy)
        return;
    t = mono_us();
    while (copy_busy)
        futex(&copy_busy, 0 | 128, 1, 0);   /* FUTEX_WAIT_PRIVATE while 1 */
    copy_waits++;
    copy_wait_us += (u32)(mono_us() - t);
}
static void *copy_thread(void *arg)
{
    (void)arg;
    for (;;) {
        while (!copy_busy)
            futex(&copy_busy, 0 | 128, 0, 0);
        orig_update_screen();
        __sync_synchronize();
        copy_busy = 0;
        futex(&copy_busy, 1 | 128, 0x7fffffff, 0);
        /* the SDL video thread may have looked before the copy was done: wake it again (section 3) */
        __sync_fetch_and_add(&frame_seq, 1);
        futex(&frame_seq, 1 | 128, 0x7fffffff, 0);
    }
    return 0;
}
static void dsfast_update_screen(void)
{
    static u32 calls;
    s64 t0 = mono_us();
    u32 d;
    calls++;
    copy_wait();                             /* the previous copy, if it is still going */
    /* the first 30 calls draw directly in the SDL layer (its prepare_time) */
    static int hires_ok = -1;
    if (hires_ok < 0)
        hires_ok = getenv("DSFAST_HIRESCOPY") != 0;   /* test: also in high resolution */
    if (copy_mode == 1 && calls > 40 && (hires_ok || (!*(u8 *)(0x0aee952cu + 0x19) && !*(u8 *)(0x0aee952cu + 28 + 0x19))) &&
        t0 - last_frame_us < 100000) {
        static int started;
        if (!started) {
            unsigned long th;
            started = 1;
            pthread_create(&th, 0, copy_thread, 0);   /* placed on core 1 by pthread_create below */
        }
        copy_busy = 1;
        futex(&copy_busy, 1 | 128, 1, 0);
        us_async++;
    } else {
        orig_update_screen();
        us_sync++;
    }
    d = (u32)(mono_us() - t0);
    us_main_sum10 += d / 10;
    if (d > us_main_max)
        us_main_max = d;
}
/* The SDL layer throws a frame away when the video thread still has the one before in hand, and that thread waits for
   the screen with a frame in hand whenever the 3 pages are full: the emulation is early then (after a light frame of a
   30-fps game). The next heavy stretch found one frame less in store, and a refresh went by without a new frame: 25-30
   times a minute in GTA Chinatown Wars, the more often the faster the emulation got. So in 30-fps games (pair pacing
   on) the emulation, early as it is, waits for room instead. The pages stay full: 11 ms more from emulation to screen
   on average in GTA (the longest is the same), so other games, which lose hardly any, are left alone. (Dropping the
   older frame in place of the new one was tried: same refreshes without a new frame.) */
static void vid_room(void)
{
    s64 t0, t;
    if (!vid_busy || flip_state != 1 || !room_mode || (!is_30fps && (pr_hist & 0xff) != 0x55 && (pr_hist & 0xff) != 0xaa) || !g_sys || CFG(g_sys, FAST_FORWARD))
        return;
    t0 = t = mono_us();
    vid_waiter = 1;
    while (vid_busy && t - t0 < 18000) {
        struct timespec ts = { 0, 20000000 };
        int l = vid_loops;
        if (vid_busy)
            futex(&vid_loops, 0 | 128, l, &ts);
        t = mono_us();
    }
    vid_waiter = 0;
    vid_waits++;
    vid_wait_us += (u32)(t - t0);
    vid_wait_frame = t - t0;
}
/* With the rebuilt libSDL2 (zero-copy, mmiyoo_get_nds exported) sdl_update_screen only hands the finished
   frame to the video thread, but that thread sleeps in usleep(0) (section 3) until system_frame_sync, which
   in high resolution comes several ms later (rest of the frame, 3D). Measured, GTA CTW hires with the 3D screen
   shown: 4.5 ms average from hand-off to the start of drawing, and 12% of the frames dropped because the next
   one came while the video thread was still busy. So wake it right at the hand-off. Only when the frame before
   was drawn too: after a skipped frame (manual frameskip 1, 30-fps pair pacing) the next hand-off is 33 ms away,
   and drawing during the heavy frame instead of after it cost pair pacing its gain (GTA CTW hires, frameskip 1:
   flips of 2 refreshes 468 -> 380). Called on the emulation thread, like dsfast_system_frame_sync.
   DSFAST_NO_EARLYWAKE=1: off. */
static void dsfast_update_screen_wake(void)
{
    vid_room();
    if (!vid_busy)                       /* busy: the SDL layer throws this one away */
        hand_frame = pic_drawn;
    vid_busy = 1;
    orig_update_screen();
    if (sync_count - handoff_sync <= 1) {
        ew_woken++;
        __sync_fetch_and_add(&frame_seq, 1);
        futex(&frame_seq, 1 | 128, 0x7fffffff, 0);   /* FUTEX_WAKE_PRIVATE */
    } else {
        ew_left++;
    }
    handoff_sync = sync_count;
}
/* called every frame until the SDL layer has detoured update_screen */
static void copy_setup_late(void)
{
    u32 *p = (u32 *)FN_UPDATE_SCREEN;
    if (!copy_mode && !sdl_base && sdl_nds && p[0] == 0xe51ff004u && p[1]) {
        const char *e = getenv("DSFAST_NO_EARLYWAKE");
        copy_mode = (e && e[0] == '1') ? 4 : 3;
        if (copy_mode == 3) {
            orig_update_screen = (void (*)(void))(void *)p[1];
            mprotect((void *)(FN_UPDATE_SCREEN & ~4095u), 8192, 7);
            p[1] = (u32)dsfast_update_screen_wake;
            flush_icache(p, p + 2);
        }
        return;
    }
    if (copy_mode || !sdl_base || p[0] != 0xe51ff004u || p[1] != (u32)(sdl_base + SDL_UPDATE_SCREEN))
        return;
    orig_update_screen = (void (*)(void))(void *)p[1];
    copy_mode = getenv("DSFAST_SYNCCOPY") ? 2 : 1;
    mprotect((void *)(FN_UPDATE_SCREEN & ~4095u), 8192, 7);
    p[1] = (u32)dsfast_update_screen;
    flush_icache(p, p + 2);
}

/* ------------------------------------------------------------------ 8. hidden screen */

#define FN_RENDER_SCANLINE 0x0804c9f0u
#define DS_SCREENS 0x0aee952cu   /* DraStic's 2 screens, 28 bytes each: +4 pixels, +0x19 high-res mode */
static int *sdl_nds;             /* libSDL2 v1.8 'nds' struct, dis_mode at +0x10 */
static int *sdl_dis_mode;        /* direct &nds.dis_mode when mmiyoo_get_dis_mode() is exported */
static int no_skipeb;
static int *sdl_small;           /* high resolution with the other screen in the corner */
static int *sdl_both;            /* MENU is down: both screens are drawn, for the pictures of the menu and of the saved states */
static u32 hide_tramp[4] __attribute__((aligned(16)));   /* render_scanline's first 2 instructions + jump back */
static u8 *volatile hide_a, *volatile hide_a_cap;   /* engine A (the one with 3D) and its capture settings */
static int hidden_screen(void)
{
    u8 h0 = *(u8 *)(DS_SCREENS + 0x19);
    u8 h1 = *(u8 *)(DS_SCREENS + 28 + 0x19);
    int dm;
    if (sdl_both && *(volatile int *)sdl_both)
        return -1;
    if (sdl_small && *(volatile int *)sdl_small && (h0 || h1))
        return -1;
    if (!no_skipeb) {
        if (h0 && !h1)
            return 1;
        if (h1)
            return 0;
    } else if (h0 || h1) {
        /* DSFAST_NO_SKIPEB=1: keep Beta 4's hires_3d guard */
        return -1;
    }
    dm = sdl_dis_mode ? *sdl_dis_mode : (sdl_nds ? sdl_nds[4] : -1);
    if (dm == 2 || dm == 3)           /* NDS_DIS_MODE_S0 / S1 */
        return 0;
    return -1;
}
/* ------------------------------------------------------------------ 24. 3D on both screens with one of them hidden
   The DS draws one 3D picture per frame. Games with 3D on both screens send engine A to one screen and to the other in
   turns, and keep (capture) each picture so that engine B shows it again in the frame after. With only one screen in
   sight, half of the 3D was drawn for nobody, and in its frames the screen in sight only got the picture of the frame
   before again (in high resolution a low-resolution copy of it). After 16 frames in turns, with capture, those frames
   are not drawn, as with frameskip; the last picture stays. The first frame out of turn ends it.
   It is decided where DraStic decides the frameskip (system_frame_sync, in the vertical blank: the game has already
   written POWCNT1, whose bit 15 says the screen of engine A, for the next frame). TEST: DSFAST_ALT=0. */
static int alt_mode = 1;
/* What the frame that begins is, for the 3D: 0 as always, 1 seen, 2 not drawn (its 3D is not started either: DraStic's
   thread copied the whole last picture for it). The 3D started for a seen frame is shown in the next seen one, 2 frames
   later (DraStic shows the 3D a frame late), but the emulation waited for it at the end of the seen frame, 13 ms on
   average in Spirit Tracks' opening, with core 1 idle in the frame after. Now it is waited for at the end of the frame
   that is not drawn: same picture, no more delay, both cores at work. Meanwhile the game fills the other lists of
   polygons, and in the frame after these ones, so the drawing works on a copy (ov_sort). TEST: DSFAST_OVL=0. */
/* 3: both screens in sight (or the first frames of such a scene): DraStic showed on each screen the 3D of the other one,
   a frame late. Its 3D is waited for before the lines that use it (early3d), as DraStic does without its 3D thread. */
static int alt_cur, alt_pend, ov_mode = 1, ov_ok, ov_now;
/* From the first frame in turns on: it used to be from the 4th one, and whenever a game missed a turn (Spirit Tracks' opening)
   the 3D of the other screen could be seen for a frame. TEST: DSFAST_ALTN=4. */
static u32 alt_min = 1;
static u32 alt_run, alt_last_late;
static u32 alt_pow;                /* the screen of engine A in the frame that begins (POWCNT1, bit 15) */
static void alt_follow(void *sys)
{
    u8 *vid = (u8 *)sys + 0x26aff80, *io = *(u8 **)vid;
    int last;
    u32 pow = *(unsigned short *)(io + 0x1b344) >> 15, cap = *(u32 *)(io + 0x1b0a4) >> 31, a;
    int h;
    if (pow != alt_pow && cap)
        alt_run++;
    else {
        alt_breaks += alt_run >= 16;
        alt_run = 0;
    }
    alt_pow = pow;
    last = alt_cur;
    alt_cur = 0;
    if (!alt_mode || alt_run < alt_min || CFG(sys, FAST_FORWARD))
        return;
    alt_again += alt_run < 4;
    h = alt_mode == 2 ? -1 : hidden_screen();          /* TEST: 2, as with both screens in sight */
    if (h < 0 || alt_run < 16) {
        alt_cur = 3;
        return;
    }
    a = pow || *(u32 *)((u8 *)sys + 0x857bc) ? 0 : 1;            /* as start_frame */
    if ((a ^ (*(u32 *)(DS_SCREENS + 0x6c) & 1)) == (u32)h) {
        F(sys, SKIP_NEXT) = 1;
        alt_cur = 2;
        alt_off_n++;
    } else {
        alt_last_late = too_late && !alt_last_late;             /* never two pictures in a row */
        alt_late_n += alt_last_late;
        F(sys, SKIP_NEXT) = (u8)alt_last_late;
        alt_cur = alt_last_late ? 2 : last == 2 ? 1 : 3;
    }
}
static u32 split_tramp[4] __attribute__((aligned(16)));
static void wait3d(void *v3d);
/* Games at 30 frames a second (GTA Chinatown Wars): one frame with a new 3D picture (22 ms of emulation, 7 of them waiting
   for the 3D at its end), one with nothing new (6 ms, core 1 idle, but for DraStic's copy of the last picture, 768 KB).
   The picture is only used by the lines of the second one: it is waited for right before them, and the second frame does
   not start the 3D. Same pictures at the same time, no delay added. Only while the frames keep taking turns (pr_hist,
   1 = new polygons); the drawing works on a copy of the polygons (ov_sort) in case the guess was wrong.
   The same for games at 20 frames a second (one new picture, two frames with nothing new: Animal Crossing outdoors, 10.8 ->
   8.7 ms per frame at 1600 MHz; 1109 of 1110 pictures the same with the clock of the DS stopped).
   TEST: DSFAST_PAIR=0. */
static int pr_mode = 1, pr_now, pr_pend, pr_kept;
/* The picture on the screen, for k2_lines: pic_seq changes when a new 3D picture is there to be used. In such a game the frame
   with the heavy work shows again the picture of the one before; when the 2D is the same too, nothing is put together or
   sent to the screen. Only after 32 frames taking turns without a miss: Spirit Tracks makes a picture every 2 frames and now
   and then after 3, and the ones that followed a frame without a picture came to the screen one refresh early or late (of
   1546 pictures 235 stayed 1 refresh or 4; as in low resolution with this: 26). TEST: DSFAST_REP=0. */
static int rep_mode = 1, pic_new, pic_shown;
static u32 pic_seq, pic_last;
static void pic_there(void)
{
    if (pic_new) {
        pic_new = 0;
        pic_seq++;
    }
}
static u32 pr_waited;
/* 3D on both screens, both in sight, high resolution: waiting for the 3D before the lines (alt_cur 3) shows the right picture
   but leaves no time for the two cores to work together (Spirit Tracks 46 -> 33 frames/s). With a third picture the 3D
   can come 2 frames late instead of DraStic's 1: an even number, so it is the 3D of the screen being drawn, and nobody
   waits more than before. TEST: DSFAST_TRI=0. */
#define V3D_SCAN(W) (*(u8 **)((W) + 0x249398))
/* Each picture belongs to a screen: with frames left out (frameskip) "2 frames ago" was the other one's now and then. The
   last picture of each screen is kept, the third one is drawn into. */
static int tri_mode = 1, tri_started;
static u32 tri_tag;                /* the screen of the picture being drawn */
static u8 *tri_buf, *tri_scr[2], *tri_keep;
static int tri_on(void) { return alt_cur == 3 && tri_buf && tri_scr[0] && tri_scr[1]; }
/* which picture the 3D is drawn into (the original has 2 of them) */
__attribute__((used)) static u8 *tri_choose(u32 *f, u8 *a)
{
    u8 *scan = (u8 *)f[22], *b = a + 0xc0000, *to = scan == a ? b : a, *x = tri_scr[0], *y = tri_scr[1];
    if (tri_buf && alt_cur == 3 && (x || y)) {
        if (!x || !y) {                /* the first ones: not the one there is, nor the last one drawn */
            if (!x)
                x = y;
            y = scan;
        }
        to = x != a && y != a ? a : x != b && y != b ? b : tri_buf;
    }
    f[21] = (u32)to;
    return to;
}
__attribute__((naked)) static void tri_stub(void)
{
    __asm__("mov r0, r3\n\tmov r1, r7\n\tbl tri_choose\n\t"
            "movw r12, #0x843c\n\tmovt r12, #0x0807\n\tbx r12\n");
}
/* a 3D picture is finished */
static void tri_there(u8 *W)
{
    if (alt_cur != 3)
        tri_scr[0] = tri_scr[1] = 0;
    else if (tri_started)
        tri_scr[tri_tag] = V3D_SCAN(W);
    tri_started = 0;
}
__attribute__((naked)) static void tri_stub1(void)     /* the same in low resolution */
{
    __asm__("mov r0, r3\n\tmov r1, r7\n\tbl tri_choose\n\t"
            "movw r12, #0x4b18\n\tmovt r12, #0x0807\n\tbx r12\n");
}
static void tri_setup(void)
{
    if (getenv("DSFAST_TRI") || *(u32 *)0x0807841cu != 0xe5932058u || *(u32 *)0x08078420u != 0xe1570002u ||
        *(u32 *)0x08074af8u != 0xe5932058u || *(u32 *)0x08074afcu != 0xe1570002u || !(tri_mode))
        return;
    patch(0x0807841cu, (void *)tri_stub);
    patch(0x08074af8u, (void *)tri_stub1);
    tri_mode = 2;
}
static void early3d(void)                /* before the lines of a frame, engine A */
{
    {
        volatile u8 *th = (u8 *)g_sys + 0x26aff80 + 0x34d000 + 312;
        eb_hist = eb_hist << 1 | (th[0] || th[1]);
    }
    pr_kept = 1;
    if (pr_pend) {
        s64 t0 = mono_us();
        wait3d((u8 *)g_sys + 0x26aff80 + 0x103cc0);
        pr_waited = (u32)(mono_us() - t0);
        pr_pend = 0;
        pic_there();
    }
    if (tri_on()) {
        u8 *W = (u8 *)g_sys + 0x26aff80 + 0x103cc0;
        tri_keep = V3D_SCAN(W);            /* put back by late3d */
        V3D_SCAN(W) = tri_scr[alt_pow];
        tri_n++;
    } else if (alt_cur == 3 && CFG(g_sys, CFG_THREADED_3D))
        wait3d((u8 *)g_sys + 0x26aff80 + 0x103cc0);
}
static void late3d(void)                 /* after them */
{
    if (tri_keep) {
        V3D_SCAN((u8 *)g_sys + 0x26aff80 + 0x103cc0) = tri_keep;
        tri_keep = 0;
    }
}
#include "line2x.h"
#include "keep2d.h"
#include "small.h"
/* ------------------------------------------------------------------ 25. windows of the video memory, in one go
   When a game gives a bank of video memory to another use, DraStic maps it again where it is now seen, with one system
   call for each 16 KB (24 us each). A capture swaps banks of 128 KB every frame (3D on both screens). Pages that stay
   together are asked for together here.  TEST: DSFAST_VRJOIN=0. */
#define FN_VIDEO_RENDER_SCANLINES 0x08035e38u
#define REMAP_VRAM ((int (*)(u8 *, u32, u32, u32))0x0800c17cu)      /* memory, address, bytes, place in the file */
static u32 vrs_tramp[4] __attribute__((aligned(16)));
static void vram_join(u8 *video, u32 line)
{
    u32 coarse = *(u32 *)(video + 0x1178), k, j, n, i;
    if (coarse) {
        u8 *mem = *(u8 **)video;
        const u32 *map = (const u32 *)(video + 0x98);
        u32 from = *(u32 *)(mem + 0xfc814), base = *(u32 *)(mem + 0xfc810);
        for (k = 0; k < 16; k++) {
            u32 w = *(u32 *)(video + 0x1138 + 4 * k);
            if (!(coarse >> k & 1))
                continue;
            for (j = 0; j < 32; j += n) {
                u32 pg = k * 32 + j;
                n = 1;
                if (!(w >> j & 1))
                    continue;
                while (j + n < 32 && (w >> (j + n) & 1) && map[pg + n] == map[pg])
                    n++;
                vrj_calls++;
                vrj_pages += n;
                if (REMAP_VRAM(mem, from + (pg << 14), n << 14, map[pg] - base + (pg << 14)) && n > 1) {
                    vrj_split++;
                    for (i = 0; i < n; i++)
                        REMAP_VRAM(mem, from + ((pg + i) << 14), 0x4000, map[pg] - base + ((pg + i) << 14));
                }
            }
            *(u32 *)(video + 0x1138 + 4 * k) = 0;
        }
        *(u32 *)(video + 0x1178) = 0;
    }
    ((void (*)(u8 *, u32))(void *)vrs_tramp)(video, line);
}
static void vram_join_setup(void)
{
    if (getenv("DSFAST_VRJOIN") || *(u32 *)FN_VIDEO_RENDER_SCANLINES != 0xe2803a01u ||
        *(u32 *)(FN_VIDEO_RENDER_SCANLINES + 4) != 0xe16d42f4u || *(u32 *)0x0800c17cu != 0xe16d41f4u)
        return;
    vrs_tramp[0] = *(u32 *)FN_VIDEO_RENDER_SCANLINES;
    vrs_tramp[1] = *(u32 *)(FN_VIDEO_RENDER_SCANLINES + 4);
    vrs_tramp[2] = 0xe51ff004;
    vrs_tramp[3] = FN_VIDEO_RENDER_SCANLINES + 8;
    mprotect((void *)((u32)vrs_tramp & ~4095u), 8192, 7);
    flush_icache(vrs_tramp, vrs_tramp + 4);
    patch(FN_VIDEO_RENDER_SCANLINES, (void *)vram_join);
}
/* ------------------------------------------------------------------ 21. engine B on the hidden screen: its sprites
   Its lines are not drawn (13.), but start_frame still put its sprites in order every frame (video_2d_reorder_obj). While
   engine B is hidden that is left to the flag DraStic itself uses to do it at the next line drawn. */
#define FN_REORDER_OBJ 0x0804abd8u
static u32 obj_tramp[4] __attribute__((aligned(16)));
static void obj_reorder(u8 *v2d)
{
    /* only the call from start_frame: the one made by the drawing must do it */
    if (v2d[0x97] && (u32)__builtin_return_address(0) == 0x08035d8cu) {
        int h = hidden_screen();
        if (h >= 0 && *(void **)(v2d + 0x1c) == *(void **)(DS_SCREENS + 28 * h + 4)) {
            v2d[0x96] = 1;
            return;
        }
    }
    ((void (*)(u8 *))(void *)obj_tramp)(v2d);
}
static void obj_init(void)
{
    if (*(u32 *)FN_REORDER_OBJ != 0xe590300cu || *(u32 *)(FN_REORDER_OBJ + 4) != 0xe16d42f4u ||
        *(u32 *)0x08035d88u != 0xeb005392u)
        return;
    obj_tramp[0] = *(u32 *)FN_REORDER_OBJ;
    obj_tramp[1] = *(u32 *)(FN_REORDER_OBJ + 4);
    obj_tramp[2] = 0xe51ff004;
    obj_tramp[3] = FN_REORDER_OBJ + 8;
    mprotect((void *)((u32)obj_tramp & ~4095u), 8192, 7);
    flush_icache(obj_tramp, obj_tramp + 4);
    patch(FN_REORDER_OBJ, (void *)obj_reorder);
}
static void hide_render_scanline(u8 *v2d, u8 *dst, u32 line, u8 *cap)
{
    int hidden;
    if (copy_busy)                     /* 16. the copy of the last frame still reads the screens */
        copy_wait();
    hidden = hidden_screen();
    if (!v2d[0x97]) {
        hide_a = v2d;
        hide_a_cap = cap;
        l2x_dst = dst;                 /* 20. */
        l2x_done0 = l2x_done1 = 0;
        if (line == 0)
            l2x_skip = 0;
    }
    /* v2d +0x1c: this engine's output; cap: capture settings (engine A only), +0x2d capture on */
    if (hidden >= 0 && *(void **)(v2d + 0x1c) == *(void **)(DS_SCREENS + 28 * hidden + 4) && !(cap && cap[0x2d]))
        return;
    if (prof_on) {
        s64 t = mono_us();
        ((void (*)(u8 *, u8 *, u32, u8 *))(void *)hide_tramp)(v2d, dst, line, cap);
        pf_2d += (u32)(mono_us() - t);
        pf_lines++;
        return;
    }
    if (k2_on && !v2d[0x97] && k2_scanline(v2d, dst, line))
        return;                        /* 22. */
    ((void (*)(u8 *, u8 *, u32, u8 *))(void *)hide_tramp)(v2d, dst, line, cap);
    if (k2_y >= 0 && !v2d[0x97])
        k2_after(v2d, dst);
    if (l2x_ref_on && !v2d[0x97])
        l2x_check(v2d, dst);
}
/* The 3D of a frame is not started (video_3d_start_rendering, threaded 3D) while engine A has been on the
   hidden screen, without display capture, for 8 frames in a row: games with 3D on both screens move it
   from screen to screen every frame (and capture it) and never get there. */
#define FN_VIDEO_3D_START_RENDERING 0x08078a94u
static u32 hide3d_tramp[4] __attribute__((aligned(16)));
static u32 hide3d_streak;
static void bins_sort(void);
static void gt_sync(void);
/* The textures have changed since the last 3D picture was started: what DraStic's update_texture_cache looks at (banks of
   video memory written to or given to another use). Called when a picture is not started, so that a change which is
   undone before the next one is not missed (a bank taken away to be filled and given back). */
static void tex_changed(void *v3d)
{
    volatile u32 *t = (volatile u32 *)(*(u8 **)((u8 *)v3d + 0x35ab8c) + 0x4000);
    u32 a = t[4], b = t[6], x = a ^ t[5], y = b ^ t[7];
    if (x) {
        t[2] |= x;
        t[5] = a;
    }
    if (y) {
        t[3] |= y;
        t[7] = b;
    }
}
/* DraStic's 3D thread converts the textures of the picture (video memory -> 32 bit) while it sorts the polygons, at the
   beginning. The game goes on meanwhile, and may take a bank of textures away to load others: the picture had wrong ones
   for a frame (GTA; DraStic too), two in the pairs above. Now the game waits there until they are converted: rare. */
#define FN_REMAP_VRAM 0x0802f694u
static u32 rv_tramp[4] __attribute__((aligned(16)));
static volatile int tex_busy;
static void tex_remap(u8 *video, u32 a, u32 bank, u32 value)
{
    if (tex_busy && bank < 7 && *(u32 *)(video + bank * 16 + 12) != value) {
        volatile u8 *th = video + 0x34d000 + 312;          /* asked for, at work */
        s64 t0 = mono_us(), t = t0;
        while (tex_busy && (th[0] || th[1]) && t - t0 < 100000) {
            struct timespec ts = { 0, 1000000 };
            futex(&tex_busy, 0 | 128, 1, &ts);
            t = mono_us();
        }
        tex_n++;
        tex_us += (u32)(t - t0);
    }
    if (es_win) {
        volatile u32 *t = (volatile u32 *)(*(u8 **)(video + 0x35ab8c) + 0x4000);
        u32 x = t[4], y = t[6];
        ((void (*)(u8 *, u32, u32, u32))(void *)rv_tramp)(video, a, bank, value);
        if (x != t[4] || y != t[6]) {                     /* textures */
            es_k++;
            if (es_on) {                                  /* the 3D that was started ahead of time (53.) is not to be shown */
                es_spoil = es_abort = 1;
                tex_changed(video);
            } else if (es_k == es_pred)
                es_start();
        }
        return;
    }
    ((void (*)(u8 *, u32, u32, u32))(void *)rv_tramp)(video, a, bank, value);
}
static void tex_ready(void)              /* on the 3D thread */
{
    if (tex_busy) {
        tex_busy = 0;
        futex(&tex_busy, 1 | 128, 1, 0);
    }
}
static void tex_setup(void)
{
    if (*(u32 *)FN_REMAP_VRAM != 0xe302c008u || getenv("DSFAST_TEX"))
        return;
    rv_tramp[0] = *(u32 *)FN_REMAP_VRAM;
    rv_tramp[1] = *(u32 *)(FN_REMAP_VRAM + 4);
    rv_tramp[2] = 0xe51ff004;
    rv_tramp[3] = FN_REMAP_VRAM + 8;
    mprotect((void *)((u32)rv_tramp & ~4095u), 8192, 7);
    flush_icache(rv_tramp, rv_tramp + 4);
    patch(FN_REMAP_VRAM, (void *)tex_remap);
}
static void hide3d_start_rendering(void *v3d, u32 arg)
{
    gt_sync();
    es_win = 0;
    es_pred = es_k;
    if (es_on && es_keep((u8 *)v3d, arg)) {
        int hid = hidden_screen();
        pr_hist = pr_hist << 1 | 1;
        a9_follow(g_sys, 1);
        pr_now = 0;
        tri_started = 1;
        tri_tag = alt_pow;
        hide3d_streak = hid >= 0 && hide_a && *(void **)(hide_a + 0x1c) == *(void **)(DS_SCREENS + 28 * hid + 4) && !(hide_a_cap && hide_a_cap[0x2d]);
        return;
    }
    u32 dc = *(u32 *)((u8 *)v3d + 0x35abc0);
    int chg = *((u8 *)v3d + 0x35ac07) != 0, copy = ov_ok && !(dc & 0x4000) && CFG(g_sys, CFG_THREADED_3D);
    pr_hist = pr_hist << 1 | (u32)chg;
    a9_follow(g_sys, chg);
    pr_now = 0;
    if (pr_pend) {
        if (arg || (!chg && !alt_cur && !(dc & 0x4000))) {
            tex_changed(v3d);
            return;                        /* nothing new: the picture on its way is the one to show */
        }
        wait3d((u8 *)v3d + 0x103cc0);
        pr_pend = 0;
        pr_miss++;
        pic_there();
    }
    if (alt_pend && alt_cur != 2) {        /* the frames stopped taking turns */
        wait3d((u8 *)v3d + 0x103cc0);
        alt_pend = 0;
    }
    if (alt_cur == 2 || (alt_cur == 3 && arg && tri_buf)) {    /* (a frame left out: nothing is drawn over the pictures) */
        tex_changed(v3d);
        return;
    }
    tri_started = 1;
    tri_tag = alt_pow;
    /* (v3d is the 'video' of start_rendering's caller; its settings of the 3D are at +0x35abc0: bit 14, a picture in the
       video memory behind the 3D, is read while it draws) */
    ov_now = alt_cur == 1 && copy;
    int hidden = hidden_screen();
    u8 *a = hide_a, *cap = hide_a_cap;
    if (hidden >= 0 && a && *(void **)(a + 0x1c) == *(void **)(DS_SCREENS + 28 * hidden + 4) && !(cap && cap[0x2d])) {
        if (++hide3d_streak > 8) {
            tex_changed(v3d);
            return;
        }
    } else
        hide3d_streak = 0;
    if (pr_mode && copy && !arg && !alt_cur && ((pr_hist & 0xff) == 0x55 || (pr_hist & 0x1ff) == 0x49) && pr_kept)
        pr_now = ov_now = 1;
    if (es_mode4 && !arg && chg && !(dc & 0x4000) && !alt_cur && !pr_now) {     /* (test: twice at line 215, compared) */
        ((void (*)(void *, u32))(void *)hide3d_tramp)(v3d, 0);
        es_twice((u8 *)v3d);
    }
    bins_sort();
    pic_new = 1;
    tex_busy = ov_ok && !arg && CFG(g_sys, CFG_THREADED_3D);
    ((void (*)(void *, u32))(void *)hide3d_tramp)(v3d, arg);
}
/* ------------------------------------------------------------------ 11. 3D split over both cores when needed
   DraStic splits the 3D picture in bins and reads batch_threads_3d_count (sys+0x857b4) every frame: bin i goes
   to thread i % count. Its 3 helper threads always exist. While the emulation keeps waiting for the 3D
   (video_3d_finish_rendering over 1 ms in 4 of the last 16 frames: 3D on both screens, heavy scenes), the
   count is 3, so a third of the bins is drawn on core 0 by the first helper; otherwise it is 1, as normal. */
#define FN_VIDEO_3D_FINISH_RENDERING 0x08078b68u
#define CFG_BATCH_3D 0x7b4
static u32 split_hist;
static u32 batch3d_max = 3;
static volatile int main_waits;                 /* section 18: the emulation is waiting for the 3D */
static void helper_wake(void);
/* DraStic's wait for its 3D thread. main_waits: core 0's half of the picture is only drawn while the emulation waits */
static void wait3d(void *v3d)
{
    main_waits = 1;
    helper_wake();
    ((void (*)(void *))(void *)split_tramp)(v3d);
    main_waits = 0;
}
static void split_finish_rendering(void *v3d)
{
    s64 t0 = mono_us();
    u32 h, c, x;
    if (alt_cur == 1 && ov_now) {
        alt_pend = 1;
        ov_n++;
        return;
    }
    if (pr_now) {
        pr_now = 0;
        pr_pend = 1;
        pr_n++;
        split_n++;
        return;
    }
    alt_pend = pr_pend = 0;
    t0 -= pr_waited;
    pr_waited = 0;
    pic_there();
    if (tri_mode == 2) {
        if (alt_cur == 3 && !tri_buf) {
            u8 *m = (u8 *)malloc(0xc0000 + 128);
            tri_buf = m ? (u8 *)(((u32)m + 127) & ~127u) : 0;
            if (!m)
                tri_mode = 0;
        }
    }
    wait3d(v3d);
    es_check((u8 *)v3d - 0x103cc0);
    if (tri_mode)
        tri_there((u8 *)v3d);
    if (prof_on)
        pf_wait3d += (u32)(mono_us() - t0);
    h = (split_hist << 1) | (mono_us() - t0 > 1000);
    split_hist = h;
    for (c = 0, x = h & 0xffff; x; x &= x - 1)
        c++;
    if (g_sys) {
        u32 n = batch3d_max;
        CFG(g_sys, CFG_BATCH_3D) = c >= 4 ? n : c == 0 ? 1 : CFG(g_sys, CFG_BATCH_3D) == n ? n : 1;
        split_n++;
        if (CFG(g_sys, CFG_BATCH_3D) > 1)
            split_on++;
    }
}

__attribute__((visibility("hidden"))) int dsfast_should_skip_eb(const u8 *video)
{
    int hidden = hidden_screen();
    if (hidden < 0)
        return 0;
    return *(void *const *)(video + 0x82d30 + 0x1c) == *(void *const *)(DS_SCREENS + 28 * hidden + 4);
}

/* Called by dsfast_engine_b_tramp after skipping hidden Engine B: run video_2d_render_scanlines on it
   with screen_ptr (v2d +0x1c) cleared, as DraStic does for a skipped frame, so its event queue (deferred
   palette, OAM and 2D register writes of this frame) still reaches palette_ram / the engine state but
   nothing is drawn. A POWCNT1 event in the queue may set a new screen_ptr: keep that one. */
__attribute__((visibility("hidden"))) void dsfast_eb_events_only(u8 *video)
{
    u8 *v2d = video + 0x82d30;
    void *saved = *(void **)(v2d + 0x1c);
    *(void **)(v2d + 0x1c) = 0;
    ((void (*)(u8 *, u32, u32, void *))0x0804f480u)(v2d, 0, 191, 0);
    if (!*(void **)(v2d + 0x1c))
        *(void **)(v2d + 0x1c) = saved;
}

extern void dsfast_engine_b_tramp(void);

/* the copy of the polygons: DraStic's 'geometry' up to its command queue, only what the frame uses. On the 3D thread */
#define FN_YSORT_4X 0x0807571cu
#define FN_BIN_4X   0x08076010u
#define FN_YSORT_1X 0x08071f04u
#define FN_BIN_1X   0x080727f0u
#define GEO_BYTES   0x61ab4u
extern void *memcpy(void *d, const void *s, unsigned int n);
static u32 ys_tramp[4] __attribute__((aligned(16))), bp_tramp[4] __attribute__((aligned(16)));
static u32 ys1_tramp[4] __attribute__((aligned(16))), bp1_tramp[4] __attribute__((aligned(16)));
static u8 *ov_mem, *ov_geo, *ov_from;
typedef void ov_fn(u8 *, u8 *, u8 *, u8 *, u32);
static void ov_sort_(ov_fn *next, u8 *geo, u8 *bins, u8 *polys, u8 *verts, u32 alpha)
{
    u8 *v3d = bins - 0x180000, *g = geo;
    u32 i;
    if (ov_now) {
        u32 o = (u32)(verts - geo);
        /* at the same place of a 64 byte line as the original: the drawing reads it with aligned loads */
        ov_geo = (u8 *)(((u32)ov_mem + 63) & ~63u) + ((u32)geo & 63);
        memcpy(ov_geo, geo, 0x9a9c);
        memcpy(ov_geo + o, verts, *(u32 *)(verts + 0x18000) * 16);
        *(u32 *)(ov_geo + o + 0x18000) = *(u32 *)(verts + 0x18000);
        for (i = 0; i < 2; i++) {        /* opaque and translucent */
            u8 *p = polys + i * 0x14008;
            u32 q = (u32)(p - geo), n = *(u32 *)(p + 0xa000);
            memcpy(ov_geo + q, p, (n > 2048 ? 2048 : n) * 20);
            *(u32 *)(ov_geo + q + 0xa000) = n;
        }
        ov_from = geo;
        g = ov_geo;
    } else
        ov_from = 0;
    for (i = 0; i < 4; i++)
        *(u8 **)(v3d + 0x198080 + i * 147648 + 0x24004) = g;
    next(g, bins, polys - geo + g, verts - geo + g, alpha);
}
static void ov_bins_(ov_fn *next, u8 *geo, u8 *bins, u8 *polys, u8 *verts, u32 alpha)
{
    if (ov_from == geo)
        next(ov_geo, bins, polys - geo + ov_geo, verts - geo + ov_geo, alpha);
    else
        next(geo, bins, polys, verts, alpha);
    tex_ready();
}
/* high and low resolution */
static void ov_sort(u8 *g, u8 *b, u8 *p, u8 *v, u32 a) { ov_sort_((ov_fn *)(void *)ys_tramp, g, b, p, v, a); }
static void ov_bins(u8 *g, u8 *b, u8 *p, u8 *v, u32 a) { ov_bins_((ov_fn *)(void *)bp_tramp, g, b, p, v, a); }
static void ov_sort1(u8 *g, u8 *b, u8 *p, u8 *v, u32 a) { ov_sort_((ov_fn *)(void *)ys1_tramp, g, b, p, v, a); }
static void ov_bins1(u8 *g, u8 *b, u8 *p, u8 *v, u32 a) { ov_bins_((ov_fn *)(void *)bp1_tramp, g, b, p, v, a); }
static void ov_hook(u32 *tramp, u32 at, void *to)
{
    tramp[0] = *(u32 *)at;
    tramp[1] = *(u32 *)(at + 4);
    tramp[2] = 0xe51ff004;
    tramp[3] = at + 8;
    mprotect((void *)((u32)tramp & ~4095u), 8192, 7);
    flush_icache(tramp, tramp + 4);
    patch(at, to);
}
static void ov_setup(void)
{
    const char *e = getenv("DSFAST_OVL"), *q = getenv("DSFAST_PAIR");
    if (q)
        pr_mode = q[0] != '0';
    if (getenv("DSFAST_REP"))
        rep_mode = 0;
    if (e)
        ov_mode = e[0] - '0';
    if (!ov_mode || *(u32 *)FN_YSORT_4X != 0xe16d42f4u || *(u32 *)(FN_YSORT_4X + 4) != 0xe281ca0au ||
        *(u32 *)FN_BIN_4X != 0xe16d42f4u || *(u32 *)(FN_BIN_4X + 4) != 0xe1cd60f8u ||
        *(u32 *)FN_YSORT_1X != 0xe16d42f4u || *(u32 *)(FN_YSORT_1X + 4) != 0xe2814a03u ||
        *(u32 *)FN_BIN_1X != 0xe16d42f4u || *(u32 *)(FN_BIN_1X + 4) != 0xe1cd60f8u || !(ov_mem = (u8 *)malloc(GEO_BYTES + 128)))
        return;
    ov_hook(ys_tramp, FN_YSORT_4X, (void *)ov_sort);
    ov_hook(bp_tramp, FN_BIN_4X, (void *)ov_bins);
    ov_hook(ys1_tramp, FN_YSORT_1X, (void *)ov_sort1);
    ov_hook(bp1_tramp, FN_BIN_1X, (void *)ov_bins1);
    ov_ok = 1;
    tex_setup();
}

#include "geo.h"
static void hide_setup(void)
{
    int *(*get_dm)(void) = (int *(*)(void))dlsym((void *)0, "mmiyoo_get_dis_mode");
    int *(*get_nds)(void) = (int *(*)(void))dlsym((void *)0, "mmiyoo_get_nds");
    int *(*get_sb)(void) = (int *(*)(void))dlsym((void *)0, "mmiyoo_get_show_both");
    int *(*get_sm)(void) = (int *(*)(void))dlsym((void *)0, "mmiyoo_get_small_hires");
    int *(*get_pp)(void) = (int *(*)(void))dlsym((void *)0, "mmiyoo_get_pen_pos");
    u8 *init = (u8 *)dlsym((void *)0, "SDL_Init");
    const char *noeb = getenv("DSFAST_NO_SKIPEB");
    const char *nop30 = getenv("DSFAST_NO_PAIR30");
    ck_setup();
    if (getenv("DSFAST_LATE")) {
        char *q = getenv("DSFAST_LATE");
        late_lim = 0;
        while (*q >= '0' && *q <= '9') late_lim = late_lim * 10 + (*q++ - '0');
        late_lim *= -3000;
    }
    if (getenv("DSFAST_ALT"))
        alt_mode = getenv("DSFAST_ALT")[0] - '0';
    if (getenv("DSFAST_AUTO"))
        auto_mode = getenv("DSFAST_AUTO")[0] - '0';
    if (getenv("DSFAST_LATEHI")) {
        char *q = getenv("DSFAST_LATEHI");
        late_hi = 0;
        while (*q >= '0' && *q <= '9') late_hi = late_hi * 10 + (*q++ - '0');
        late_hi *= -3000;
    }
    if (getenv("DSFAST_EBC"))
        eb_core1 = getenv("DSFAST_EBC")[0] - '0';
    if (getenv("DSFAST_ROOM"))
        room_mode = getenv("DSFAST_ROOM")[0] - '0';
    if (noeb && noeb[0] == '1')
        no_skipeb = 1;
    if (get_sb)
        sdl_both = get_sb();
    if (get_sm)
        sdl_small = get_sm();
    if (get_pp)
        sdl_pen_pos = get_pp();
    sdl_ours = get_nds != 0;
    if (get_dm)
        sdl_dis_mode = get_dm();
    if (get_nds)
        sdl_nds = get_nds();     /* rebuilt libSDL2: no fixed offsets; sdl_base stays 0, so copy_thread stays off */
    /* with stock libSDL2 v1.8: SDL_Init at 0x35470, process_screen (push r4-r11, lr) at 0xe6178 */
    else if (init && *(u32 *)(init - 0x35470 + 0xe6178) == 0xe92d4ff0u) {
        sdl_nds = (int *)(init - 0x35470 + 0x16e4a0);
        sdl_base = init - 0x35470;
    }
    if (!sdl_dis_mode && !sdl_nds && no_skipeb)
        return;
    hide_tramp[0] = *(u32 *)FN_RENDER_SCANLINE;         /* strd r4, r5, [sp, #-36]! */
    hide_tramp[1] = *(u32 *)(FN_RENDER_SCANLINE + 4);   /* movw r5, #0x2008 */
    hide_tramp[2] = 0xe51ff004;                          /* ldr pc, [pc, #-4] */
    hide_tramp[3] = FN_RENDER_SCANLINE + 8;
    mprotect((void *)((u32)hide_tramp & ~4095u), 8192, 7);
    flush_icache(hide_tramp, hide_tramp + 4);
    patch(FN_RENDER_SCANLINE, (void *)hide_render_scanline);
    l2x_init();
    hide3d_tramp[0] = *(u32 *)FN_VIDEO_3D_START_RENDERING;        /* strd r4, r5, [sp, #-32]! */
    hide3d_tramp[1] = *(u32 *)(FN_VIDEO_3D_START_RENDERING + 4);  /* mov r4, r0 */
    hide3d_tramp[2] = 0xe51ff004;
    hide3d_tramp[3] = FN_VIDEO_3D_START_RENDERING + 8;
    mprotect((void *)((u32)hide3d_tramp & ~4095u), 8192, 7);
    flush_icache(hide3d_tramp, hide3d_tramp + 4);
    patch(FN_VIDEO_3D_START_RENDERING, (void *)hide3d_start_rendering);
    if (!no_skipeb && *(u32 *)0x08035facu == 0xe59d9008u && *(u32 *)0x08035fb0u == 0xe30a8c98u)
        patch(0x08035facu, (void *)dsfast_engine_b_tramp);
}

/* ------------------------------------------------------------------ 17. where a frame's time goes (DSFAST_PROF=1)
   For studies only (the timing itself costs a little): per frame, separately for frames drawn and skipped,
   the time of the 2D lines (render_scanline, on the emulation thread), the emulation's waits for the 3D
   (video_3d_finish_rendering) and the 3D work of all threads (video_3d_render_bins_1x/4x). In dsfast.log. */
#define FN_RENDER_BINS_1X 0x08074338u
#define FN_RENDER_BINS_4X 0x08077b80u
static int prof_on;
static u32 pf_2d, pf_wait3d, pf_lines;
static volatile u32 pf_3d;
static u32 pd[2][6], pd_hist[2][64];        /* [skipped, drawn]: n, work, 2d, wait3d, 3d, lines */
static int prof_drawn = 1;
static u32 bins1_tramp[4] __attribute__((aligned(16))), bins4_tramp[4] __attribute__((aligned(16)));
static void prof_bins1(void *a)
{
    s64 t = mono_us();
    ((void (*)(void *))(void *)bins1_tramp)(a);
    __sync_fetch_and_add(&pf_3d, (u32)(mono_us() - t));
}
static void prof_bins4(void *a)
{
    s64 t = mono_us();
    ((void (*)(void *))(void *)bins4_tramp)(a);
    __sync_fetch_and_add(&pf_3d, (u32)(mono_us() - t));
}
/* end of a frame (from system_frame_sync): w = its emulation time, drawn_next = it will draw the next one */
static void prof_frame(u32 w, int counted, int drawn_next)
{
    u32 *p = pd[prof_drawn], d3 = __sync_lock_test_and_set(&pf_3d, 0);
    if (counted) {
        p[0]++;
        p[1] += w / 10;
        p[2] += pf_2d / 10;
        p[3] += pf_wait3d / 10;
        p[4] += d3 / 10;
        p[5] += pf_lines;
        pd_hist[prof_drawn][w / 1000 < 63 ? w / 1000 : 63]++;
    }
    pf_2d = pf_wait3d = pf_lines = 0;
    prof_drawn = drawn_next;
}
/* ------------------------------------------------------------------ 18. 3D 4x bin work-stealing
   Replace static modulo assignment (bin i -> thread i % count) in video_3d_render_bins_4x with an
   atomic 0..11 bin counter when multi-threaded 3D is active. Because Main Thread runs at nice -5 on
   core 0, helper w0 sleeps while core 0 finishes CPU/Geom/2D; work-stealing lets core 1 claim bins
   1..11 without stalling on w0, while w0 picks up remaining bins as soon as main hits finish_rendering. */
#define FN_VIDEO_3D_RENDER_BINS_4X 0x08077b80u
#define FN_UPDATE_FRAME_3D_4X_PREP 0x080785acu
extern volatile u32 dsfast_next_bin;
extern void dsfast_prep_bins_4x(void);
static int steal3d_on;
static u32 steal_tramp[4] __attribute__((aligned(16)));
/* The bins (32 lines each) go out from the heaviest to the lightest, by the time each one took in the 3D frame before:
   in the order of the screen the last one was often a heavy one, and one core drew it alone while the other waited
   (measured in Mario Kart DS: 3 ms per frame in the frames over 20 ms).
   And the helper on core 0 draws only while the emulation waits for the 3D: before, the scheduler gave it slices of
   5 ms in the middle of the emulation's own work, now and then for nothing (GTA: 1 heavy frame in 8). */
static u8 bin_order[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
static u32 bin_us[12];
static volatile u32 bins_done;
static volatile int helper_seq;
static int no_binsort, no_gate;
static void helper_wake(void)
{
    __atomic_fetch_add(&helper_seq, 1, __ATOMIC_SEQ_CST);
    futex(&helper_seq, 1 | 128, 1, 0);           /* FUTEX_WAKE_PRIVATE */
}

static void bins_sort(void)                      /* emulation thread, before a new 3D frame; the last one is over */
{
    int i, j;
    if (no_binsort || bins_done != 12)
        return;
    for (i = 1; i < 12; i++) {                   /* nearly in order already: 12 to 30 steps */
        u8 b = bin_order[i];
        for (j = i; j > 0 && bin_us[bin_order[j - 1]] < bin_us[b]; j--)
            bin_order[j] = bin_order[j - 1];
        bin_order[j] = b;
    }
    bins_done = 0;
}
static u32 thread_us(void) { struct timespec ts; clock_gettime(3, &ts); return (u32)ts.tv_sec * 1000000u + (u32)ts.tv_nsec / 1000; }

#include "hidden.h"
static void sm_draw_bin(u8 *rt, u32 bin, void (*orig)(u8 *), int lo)
{
    if (hid_on == 2)
        hid_check(rt, bin, orig, lo);
    else if (hid_on)
        hid_draw(rt, bin, orig, lo);
    else
        orig(rt);
}
static void sm_plain(u8 *rt, u32 bin, void (*orig)(u8 *), int lo) { (void)bin; (void)lo; orig(rt); }     /* one core: as it was, without hidden.h */
#include "same.h"
static void dsfast_render_bins_4x(u8 *rt)
{
    void (*orig)(u8 *) = (void (*)(u8 *))(void *)steal_tramp;
    u8 orig_base = rt[0x240aa];
    u8 orig_inter = rt[0x240ab];
    s64 t = prof_on ? mono_us() : 0;
    if (orig_inter <= 1) {
        if (sm_mode) {
            u32 b;
            rt[0x240ab] = 12;
            for (b = 0; b < 12; b++) {
                rt[0x240aa] = (u8)b;
                sm_bin(rt, b, sm_plain, orig);
            }
            rt[0x240aa] = orig_base;
            rt[0x240ab] = orig_inter;
        } else
            orig(rt);
        if (prof_on)
            __sync_fetch_and_add(&pf_3d, (u32)(mono_us() - t));
        return;
    }
    rt[0x240ab] = 12; /* __aeabi_idiv(12, 12) == 1 bin per call */
    for (;;) {
        u32 bin, c;
        if (orig_base && !no_gate) {             /* the helper */
            for (;;) {
                int seq = helper_seq;
                struct timespec ts = { 0, 20000000 };
                __sync_synchronize();
                if (main_waits || dsfast_next_bin >= 12)
                    break;
                futex(&helper_seq, 0 | 128, seq, &ts);   /* FUTEX_WAIT_PRIVATE */
            }
        }
        bin = __atomic_fetch_add(&dsfast_next_bin, 1, __ATOMIC_RELAXED);
        if (bin >= 12)
            break;
        ck_check();
        bin = bin_order[bin];
        c = thread_us();
        rt[0x240aa] = (u8)bin;
        if (!es_abort) {
            if (sm_mode)
                sm_bin(rt, bin, sm_draw_bin, orig);
            else
                sm_draw_bin(rt, bin, orig, 0);
            bin_us[bin] = thread_us() - c;
        }
        __atomic_fetch_add(&bins_us, bin_us[bin], __ATOMIC_RELAXED);
        __atomic_fetch_add(&bins_done, 1, __ATOMIC_RELEASE);
    }
    rt[0x240aa] = orig_base;
    rt[0x240ab] = orig_inter;
    if (!orig_base && !no_gate)
        helper_wake();                           /* no bins left: the helper may leave */
    if (prof_on)
        __sync_fetch_and_add(&pf_3d, (u32)(mono_us() - t));
}

#include "early.h"
static void steal3d_setup(void)
{
    const char *off = getenv("DSFAST_NO_STEAL"), *k = getenv("DSFAST_BINS");   /* TEST: DSFAST_BINS=0 none, 1 order, 2 gate */
    if (k && *k >= '0' && *k <= '2') {
        no_binsort = *k != '1';
        no_gate = *k != '2';
    }
    if (off && off[0] == '1')
        return;
    if (*(u32 *)FN_UPDATE_FRAME_3D_4X_PREP != 0xe5943004u ||
        *(u32 *)(FN_UPDATE_FRAME_3D_4X_PREP + 4) != 0xe285296fu)
        return;
    if (*(u32 *)FN_VIDEO_3D_RENDER_BINS_4X != 0xe2803909u ||
        *(u32 *)(FN_VIDEO_3D_RENDER_BINS_4X + 4) != 0xe16d42f4u)
        return;
    steal_tramp[0] = *(u32 *)FN_VIDEO_3D_RENDER_BINS_4X;       /* add r3, r0, #0x24000 */
    steal_tramp[1] = *(u32 *)(FN_VIDEO_3D_RENDER_BINS_4X + 4); /* strd r4, [sp, #-36]! */
    steal_tramp[2] = 0xe51ff004u;
    steal_tramp[3] = FN_VIDEO_3D_RENDER_BINS_4X + 8;
    mprotect((void *)((u32)steal_tramp & ~4095u), 8192, 7);
    flush_icache(steal_tramp, steal_tramp + 4);
    patch(FN_UPDATE_FRAME_3D_4X_PREP, (void *)dsfast_prep_bins_4x);
    patch(FN_VIDEO_3D_RENDER_BINS_4X, (void *)dsfast_render_bins_4x);
    steal3d_on = 1;
    /* It only runs while the emulation waits, so it no longer has to be polite: at +5 the other 2D engine (or anything
       else on core 0) kept it from drawing, or just from saying that it was done, for 3 to 6 ms with both cores waiting. */
    if (!no_gate)
        nice_hi[3] = -6;
}

static void prof_setup(void)
{
    if (!getenv("DSFAST_PROF"))
        return;
    prof_on = 1;
    bins1_tramp[0] = *(u32 *)FN_RENDER_BINS_1X;          /* add r3, r0, #0x24000 */
    bins1_tramp[1] = *(u32 *)(FN_RENDER_BINS_1X + 4);    /* strd r4, r5, [sp, #-36]! */
    bins1_tramp[2] = 0xe51ff004;
    bins1_tramp[3] = FN_RENDER_BINS_1X + 8;
    mprotect((void *)((u32)bins1_tramp & ~4095u), 8192, 7);
    flush_icache(bins1_tramp, bins1_tramp + 4);
    patch(FN_RENDER_BINS_1X, (void *)prof_bins1);
    if (!steal3d_on) {
        bins4_tramp[0] = *(u32 *)FN_RENDER_BINS_4X;
        bins4_tramp[1] = *(u32 *)(FN_RENDER_BINS_4X + 4);
        bins4_tramp[2] = 0xe51ff004;
        bins4_tramp[3] = FN_RENDER_BINS_4X + 8;
        mprotect((void *)((u32)bins4_tramp & ~4095u), 8192, 7);
        flush_icache(bins4_tramp, bins4_tramp + 4);
        patch(FN_RENDER_BINS_4X, (void *)prof_bins4);
    }
}

static void split_setup(void)
{
    /* With 3D bin work-stealing enabled, 2 threads (1 on core 1 + idle-fill w0 on core 0) beat 3
     * by avoiding core-1 context-switching and L1/L2 thrashing between two 144 KB render targets. */
    const char *env_b = getenv("DSFAST_BATCH3D");
    if (steal3d_on)
        batch3d_max = 2;
    if (env_b && env_b[0] >= '1' && env_b[0] <= '4' && !env_b[1])
        batch3d_max = (u32)(env_b[0] - '0');
    split_tramp[0] = *(u32 *)FN_VIDEO_3D_FINISH_RENDERING;        /* strd r4, r5, [sp, #-24]! */
    split_tramp[1] = *(u32 *)(FN_VIDEO_3D_FINISH_RENDERING + 4);  /* movw r4, #0x93b8 */
    split_tramp[2] = 0xe51ff004;
    split_tramp[3] = FN_VIDEO_3D_FINISH_RENDERING + 8;
    mprotect((void *)((u32)split_tramp & ~4095u), 8192, 7);
    flush_icache(split_tramp, split_tramp + 4);
    patch(FN_VIDEO_3D_FINISH_RENDERING, (void *)split_finish_rendering);
    ov_setup();
    vram_join_setup();
    tri_setup();
}

/* ------------------------------------------------------------------ 18. 3D 4x skipped-frame copy bypass
   When a 4x frame is skipped right before finishing 3D, update_frame_3d_4x copies the entire
   512x384 (768 KB) previous color buffer via memcpy. Pointing color_buffer_render straight at
   color_buffer_last_rendered achieves the exact same reuse in a single store (DSFAST_NO_COPY3D=1). */
#define FN_3D_4X_SKIP_COPY 0x08078458u
static void copy3d_setup(void)
{
    const char *off = getenv("DSFAST_NO_COPY3D");
    u32 *p = (u32 *)FN_3D_4X_SKIP_COPY;
    if (off && off[0] == '1')
        return;
    if (p[0] == 0xe3a02703u && p[1] == 0xe28dd01cu) {
        mprotect((void *)(FN_3D_4X_SKIP_COPY & ~4095u), 8192, 7);
        p[0] = 0xe5881054u; /* str r1, [r8, #84] (color_buffer_render = color_buffer_last_rendered) */
        p[1] = 0xea000018u; /* b 0x080784c4 */
        flush_icache(p, p + 2);
    }
}

/* ------------------------------------------------------------------ 19. bit-exact NEON + PLD 3D 4x & 2D kernels */
HIDDEN extern void dsfast_resolve_bin_4x(void);
HIDDEN extern void dsfast_writeback_4x(void);
HIDDEN extern void dsfast_load_depth_4x(void);
HIDDEN extern void dsfast_load_depth_colors_id_4x(void);
HIDDEN extern void dsfast_writeback_all_pass_4x(void);
HIDDEN extern void dsfast_render_scanline_set_3d_visibility(void);
HIDDEN extern void dsfast_select_pixels_binary32(void);
HIDDEN extern void dsfast_edge_mark_4x(void);
HIDDEN extern void dsfast_edge_identify_4x(void);
HIDDEN extern void dsfast_queue_copy(void);
#undef HIDDEN

/* fog (fog.h): in the place of the loop over the 32 rows, with the registers of video_3d_resolve_bin_fog_full_4x */
extern void fog_bin_4x(void) __attribute__((visibility("hidden"))), fog_weights_4x(void) __attribute__((visibility("hidden"))), fog_modulate_4x(void) __attribute__((visibility("hidden")));
__attribute__((naked)) static void fog_stub(void)
{
    __asm__("ldr r12, [r10, #2660]\n\tsub sp, sp, #8\n\tstr r8, [sp]\n\tstr r12, [sp, #4]\n\t"
            "mov r0, r4\n\tmov r1, r6\n\tmov r2, r5\n\tmov r3, r9\n\tbl fog_bin_4x\n\tadd sp, sp, #8\n\t"
            "movw r12, #0x709c\n\tmovt r12, #0x0807\n\tbx r12\n");
}
#include "capture.h"
static void cap_setup(void)                                /* TEST: DSFAST_CAP=0 off */
{
    if (*(u32 *)0x080488d0u != 0xe16d42f4u || *(u32 *)0x08048a48u != 0xe16d42f4u || getenv("DSFAST_CAP"))
        return;
    patch(0x080488d0u, (void *)cap_blended);
    patch(0x08048a48u, (void *)cap_blended_3d);
}
static void neon3d_setup(void)
{
    static const struct { u32 addr; u32 insn; void (*fn)(void); } k[] = {
        { 0x080c50fcu, 0xe3a03020u, dsfast_resolve_bin_4x },
        { 0x080c4a90u, 0xe92d4ff0u, dsfast_writeback_4x },
        { 0x080c49d0u, 0xe282cd16u, dsfast_load_depth_4x },
        { 0x080c4a18u, 0xe92d47f0u, dsfast_load_depth_colors_id_4x },
        { 0x080c4b08u, 0xe92d4070u, dsfast_writeback_all_pass_4x },
        { 0x08048c50u, 0xe16d41f0u, dsfast_render_scanline_set_3d_visibility },
        { 0x080bef80u, 0xe92d4010u, dsfast_select_pixels_binary32 },
        { 0x080c55a0u, 0xe92d4000u, dsfast_edge_mark_4x },
        { 0x080c5658u, 0xe92d4030u, dsfast_edge_identify_4x },
        { 0x080830ccu, 0xe28c1010u, dsfast_queue_copy },
    };
    const char *off = getenv("DSFAST_NO_NEON3D");
    unsigned i;
    if (off && off[0] == '1')
        return;
    for (i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        if (*(u32 *)k[i].addr == k[i].insn)
            patch(k[i].addr, (void *)k[i].fn);
    }
    if (!getenv("DSFAST_FOG") && *(u32 *)0x08077050u == 0xe1a00005u && *(u32 *)0x08077054u == 0xe1a03008u && *(u32 *)0x08077064u == 0xeb01383du &&
        *(u32 *)0x0807707cu == 0xeb0138b0u)
        patch(0x08077050u, (void *)fog_stub);   /* TEST: DSFAST_FOG=0 off */
    /* the same where there are outlines too: its two functions on each row (the sizes and places were checked with the ones above) */
    if (!getenv("DSFAST_FOG") && *(u32 *)0x080c5160u == 0xed2d8b10u && *(u32 *)0x080c5164u == 0xe1a0c823u && *(u32 *)0x080c5274u == 0xed2d8b10u &&
        *(u32 *)0x080c5278u == 0xeeca3b90u && *(u32 *)0x080771c8u == 0xeb0137e4u && *(u32 *)0x080771dcu == 0xeb013824u) {
        patch(0x080c5160u, (void *)fog_weights_4x);
        patch(0x080c5274u, (void *)fog_modulate_4x);
    }
}

/* ------------------------------------------------------------------ 18b. the drawing of the 3D polygons
   render_polygon_flush_4x (0x08061f50; _1x in low resolution) draws the pixels that render_polygon_setup_4x listed, in some 13
   passes over buffers of one entry per pixel. The drawing of f3d_v8.h does it in one go for each row, straight from the edges:
   perspective, texture coordinates, depth test, texel, colour, alpha test, fog bit. What it does not know goes to DraStic.
   DSFAST_FAST3D=3 (launch.sh) uses it; TEST: DSFAST_FAST3D=4 draws every polygon in a copy of the rows too, lets DraStic draw and
   compares (dsfast_fast3d.txt), together with DSFAST_F3DV=8, the same drawing with DraStic's exact perspective. */
#include <arm_neon.h>
#define FN_FLUSH_4X 0x08061f50u
#define FN_RENDER_POLYGON_4X 0x080750b8u
#define FN_FLUSH_1X 0x08053a48u
#define FN_SETUP_1X 0x08061d98u
extern void *memcpy(void *d, const void *s, unsigned int n);
static int f3d_mode;
static u32 fl4_tramp[4] __attribute__((aligned(16)));
static volatile u32 f3d_vcalls, f3d_vbad, f3d_vrows;
static volatile u32 f3d_aid, f3d_acalls, f3d_abadc, f3d_aw[2];
static volatile u32 f3d_log_n, f3d_cbad, f3d_d30, f3d_dother, f3d_badfog, f3d_vfog;
static s32 f3d_logw[8][2];
static u32 f3d_log[8][8];
static u32 f3d_idlog[16][12], f3d_idn;   /* TEST: the polygon-id bytes that differ */
typedef void (*fl4_fn)(u8 *, u8 *, u8 *, u32, u32, u8 *, u32, u32, u32, u32);


/* 0: can do it; else reason (for the counters) */
static int f3d_check(u8 *rt, u8 *poly, int ext)
{
    u32 attr = *(u32 *)(poly + 4);
    u8 *tc = *(u8 **)(poly + 0xc);
    u32 w, h;
    if (((attr >> 4) & 3) && !(ext && ((attr >> 4) & 3) == 2))
        return 1;                                   /* decal / toon / shadow */
    if (!tc)
        return 3;
    w = *(unsigned short *)(tc + 0x24);
    h = *(unsigned short *)(tc + 0x26);
    if (!w || !h || (w & (w - 1)) || (h & (h - 1)))
        return 4;
    return 0;
}

/* the drawing is in f3d_draw.c (compiled with GCC -O3). TEST: DSFAST_F3DV=8 draws with DraStic's exact perspective. */
typedef int (*f3d_fn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *);
extern f3d_fn f3d_pick(int v) __attribute__((visibility("hidden")));
static int f3d_ver = 9;
static f3d_fn f3d_draw, f3d_white[2];
extern f3d_fn f3d_hpick(int white, int lo) __attribute__((visibility("hidden")));
extern f3d_fn f3d_wpick(int v, int lo) __attribute__((visibility("hidden")));
extern f3d_fn f3d_litpick(int several, int holes, int lo) __attribute__((visibility("hidden")));
static int f3d_lit;              /* the opaque polygons with a light in functions of their own */
static u32 f3d_lit_n, f3d_usual_n;
extern int f3d_fast(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, int, int, u8 *, const u32 *, int, int) __attribute__((visibility("hidden")));
static int f3d_hand = 1;         /* their rows by hand (f3d_fast.h). TEST: DSFAST_HAND=0 off, 2 check */
static u32 hand_n, hand_chk, hand_bad;
extern int f3d_hand_small __attribute__((visibility("hidden")));
typedef int (*f3d_xfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, int, const u32 *);
extern f3d_xfn f3d_xpick(int v) __attribute__((visibility("hidden")));
extern f3d_xfn f3d_xhpick(int lo) __attribute__((visibility("hidden")));
extern f3d_xfn f3d_shpick(u8 *poly, int lo) __attribute__((visibility("hidden")));
extern int f3d_tiny(u8 *, const u8 *, const u8 *, u32, u32 *, u32 *, int, int) __attribute__((visibility("hidden")));
static int f3d_tn = 1;           /* small polygons in functions of their own. TEST: DSFAST_TINY=0 */
static int f3d_sh = 1;           /* the shadows in functions of their own. TEST: DSFAST_SHD=0 */
static f3d_xfn f3d_xdraw;        /* the kinds the usual one does not draw: toon, highlight, no texture, one depth */
static f3d_fn f3d_draw1;         /* low resolution: rows of 256 */
static f3d_xfn f3d_xdraw1;
extern f3d_fn f3d_pick_lo(int v) __attribute__((visibility("hidden")));
extern f3d_xfn f3d_xpick_lo(int v) __attribute__((visibility("hidden")));
static u32 fl1_tramp[4] __attribute__((aligned(16))), su1_tramp[4] __attribute__((aligned(16)));

/* the marks of the shadows (bit 31 of the depth), kept by rows in rt + 0x24008: a first marking polygon clears the ones
   left there, a drawn shadow says that they are used */
#define LO_INLINE static inline __attribute__((always_inline))   /* lo: low resolution; the compiler makes the two versions */
LO_INLINE void f3d_marks(u8 *rt, u8 *edge, u8 *poly, u32 scan, u32 height, u32 *depth, const int lo)
{
    u32 *st = (u32 *)(rt + 0x24008), m = (height >= 32 ? ~0u : (1u << height) - 1) << scan, old = *st, r, k;
    if ((*(u32 *)(poly + 4) >> 24) & 63) {
        *st = old & ~m;
        return;
    }
    if (!(m & ~old))
        return;
    *st = old | m;
    for (r = 0; r < height; r++)
        if (!(old >> (scan + r) & 1)) {   /* (DraStic does not clear them under this polygon: it wrote back what it had read) */
            u32 x0 = *(unsigned short *)(edge + 1408 + r * 4), x1 = x0 + *(unsigned short *)(edge + 1584 + r * 4);
            for (k = 0; k < x0; k++)
                depth[(r << (9 - lo)) + k] &= 0x7fffffff;
            for (k = x1; k < (512u >> lo); k++)
                depth[(r << (9 - lo)) + k] &= 0x7fffffff;
        }
}
typedef int (*f3d_zfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, const u32 *, int);
typedef int (*f3d_zxfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, int, const u32 *, const u32 *, int);
extern f3d_zfn f3d_zpick(int v, int lo) __attribute__((visibility("hidden")));
extern f3d_zxfn f3d_zxpick(int v, int lo) __attribute__((visibility("hidden")));
static f3d_zfn f3d_zdraw[2];                 /* depth by Z instead of W; high, low resolution */
static f3d_zxfn f3d_zxdraw[2];
static volatile u32 f3d_zn[8][2], f3d_zbad[8][2];
extern int f3d_level(u8 *, u8 *, u8 *, u32, u32 *, u32 *, u8 *, const u32 *, int, int, int, int) __attribute__((visibility("hidden")));
extern int f3d_fulll __attribute__((visibility("hidden")));
static int f3d_lev = 1;                      /* upright polygons, f3d_level.h. TEST: DSFAST_F3DL=0 off */
/* the drawing of one of the kinds below. f4: 1 translucent, 2 textured, 4 one colour, 8 depth by W; ext: the extra kinds */
/* TEST, DSFAST_LIT=2: every such polygon is also drawn twice in copies, in its own function and in the usual one, and compared */
static u32 lit_chk, lit_bad, lit_px;
__attribute__((noinline)) static void lit_check(u8 *rt, u8 *edge, u8 *poly, u32 height, const u32 *color, const u32 *depth, u8 *ids, int gour, int holes, const int lo)
{
    u32 w = lo ? 256 : 512, n = w * height, i, b = 0, r0, r1, core = rt == f3d_rts[1], was = f3d_hole[core], h0, h1;
    u32 *m = (u32 *)malloc((n + 64) * 16);
    if (!m)
        return;
    for (i = 0; i < 2; i++) {
        memcpy(m + (n + 64) * i * 2, color, n * 4);
        memcpy(m + (n + 64) * (i * 2 + 1), depth, n * 4);
    }
    f3d_hole[core] = 1;
    r0 = (holes ? f3d_hpick(0, lo) : lo ? f3d_draw1 : f3d_draw)(rt, edge, poly, height, m, m + n + 64, gour, 0, ids);
    h0 = f3d_hole[core];
    f3d_hole[core] = 1;
    r1 = f3d_litpick(gour, holes, lo)(rt, edge, poly, height, m + (n + 64) * 2, m + (n + 64) * 3, gour, 0, ids);
    h1 = f3d_hole[core];
    f3d_hole[core] = was;
    for (i = 0; i < n; i++)
        b += m[i] != m[(n + 64) * 2 + i] || m[n + 64 + i] != m[(n + 64) * 3 + i];
    __sync_fetch_and_add(&lit_chk, 1);
    __sync_fetch_and_add(&lit_px, b);
    if (b || !r0 != !r1 || h0 != h1)
        __sync_fetch_and_add(&lit_bad, 1);
    free(m);
}
/* DSFAST_HAND=2: every such polygon is also drawn twice in copies, by hand and as before, and compared */
__attribute__((noinline)) static void hand_check(u8 *rt, u8 *edge, u8 *poly, u32 height, const u32 *color, const u32 *depth, const u8 *ids, int kind, int holes, const int lo, int alpha, const u32 *flat, int wconst, int zmode)
{
    u32 w = lo ? 256 : 512, n = w * height, m = n + 64, i, b = 0, core = rt == f3d_rts[1], was = f3d_hole[core], h[2];
    int r[2];
    u32 *q = (u32 *)calloc(m, 18);
    if (!q)
        return;
    for (i = 0; i < 2; i++) {
        u32 *c = q + m * 2 * i, *d = c + m;
        u8 *id = (u8 *)(q + m * 4) + m * i;
        memcpy(c, color, n * 4);
        memcpy(d, depth, n * 4);
        memcpy(id, ids, n);
        f3d_hole[core] = 1;
        if (i)
            r[i] = f3d_fast(rt, edge, poly, height, c, d, kind, holes, lo, alpha, id, flat, wconst, zmode);
        else if (zmode)
            r[i] = f3d_zxdraw[lo](rt, edge, poly, height, c, d, kind == 2 || kind == 5, alpha, id, kind > 2, 0, flat, wconst);
        else if (kind == 3)
            r[i] = f3d_shpick(poly, lo)(rt, edge, poly, height, c, d, 0, 1, id, 1, 0);
        else if (kind > 3 || flat || ((*(u32 *)(poly + 4) >> 4) & 3) == 2)
            r[i] = (holes ? f3d_xhpick(lo) : lo ? f3d_xdraw1 : f3d_xdraw)(rt, edge, poly, height, c, d, kind == 2 || kind == 5, alpha, id, kind > 3, flat);
        else
            r[i] = (alpha ? holes ? f3d_hpick(0, lo) : lo ? f3d_draw1 : f3d_draw : kind ? f3d_litpick(kind == 2, holes, lo) : holes ? f3d_hpick(1, lo) : f3d_white[lo])
                       (rt, edge, poly, height, c, d, kind == 2, alpha, id);
        h[i] = f3d_hole[core];
    }
    f3d_hole[core] = was;
    if (r[1] >= 0) {
        for (i = 0; i < m * 2; i++)
            b += q[i] != q[m * 2 + i];
        for (i = 0; i < n; i++)
            b += ((u8 *)(q + m * 4))[i] != ((u8 *)(q + m * 4))[m + i];
        __sync_fetch_and_add(&hand_chk, 1);
        if (b || !r[0] != !r[1] || h[0] != h[1])
            __sync_fetch_and_add(&hand_bad, 1);
    }
    free(q);
}
/* f3d_fast.h, where it knows the kind (-1: not) */
LO_INLINE int f3d_by_hand(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, u8 *ids, u32 flags, const u32 *flat, int ext, const int lo, int holes, int zmode)
{
    u32 pk = (*(u32 *)(poly + 4) >> 4) & 3;
    int gour = !(flags & 4), alpha = flags & 1, h = holes && pk != 3, k,
        kind = !(flags & 2) ? pk == 3 ? 3 : 4 + gour : gour ? 2 : alpha || ext || (*(u32 *)(edge + 0x420) & 0x01f801f8) != 0x01f801f8 || (*(unsigned short *)(edge + 0x582) & 0x1f8) != 0x1f8;
    if (f3d_hand == 2)
        hand_check(rt, edge, poly, height, color, depth, ids, kind, h, lo, alpha, flat, flags & 0x20, zmode);
    if ((k = f3d_fast(rt, edge, poly, height, color, depth, kind, h, lo, alpha, ids, flat, flags & 0x20, zmode)) >= 0)
        hand_n++;
    return k;
}
LO_INLINE int f3d_go(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, u8 *ids, u32 flags, const u32 *a8, int ext, const int lo, int holes)
{
    int gour = !(flags & 4), alpha = flags & 1, notex = !(flags & 2), level = f3d_lev && (flags & 6) == 6 && !(*(u32 *)(poly + 4) & 0x30) &&
        (f3d_ver != 8 || (flags & 0x20)), k, hand = f3d_hand && f3d_ver != 8 && (alpha || (*(u32 *)(poly + 4) & 0x1f0000) == 0x1f0000);   /* (the exact drawing: only the ones that DraStic also draws in equal steps) */
    if (!(flags & 8)) {
        u32 z = flags & 0x10 ? (u32)*(const unsigned short *)((const u8 *)a8 + 8) << 9 : 0;      /* (a8: its first vertex) */
        const u32 *zc = flags & 0x10 ? &z : 0;
        if (level && (k = f3d_level(rt, edge, poly, height, color, depth, ids, zc, 1, flags & 0x20, alpha, lo)) >= 0)
            return k;
        if (hand && (k = f3d_by_hand(rt, edge, poly, height, color, depth, ids, flags, zc, ext, lo, 0, 1)) >= 0)
            return k;
        return ext ? f3d_zxdraw[lo](rt, edge, poly, height, color, depth, gour, alpha, ids, notex, 0, zc, flags & 0x20)
                   : f3d_zdraw[lo](rt, edge, poly, height, color, depth, gour, alpha, ids, zc, flags & 0x20);
    }
    if (level && (k = f3d_level(rt, edge, poly, height, color, depth, ids, flags & 0x30 ? a8 : 0, 0, flags & 0x30, alpha, lo)) >= 0)
        return k;
    /* opaque, with a texture, and no row longer than 8 pixels: f3d_tiny.h */
    if (!ext && f3d_tn && (flags & 11) == 10 && (*(u32 *)(poly + 4) & 0x1f0000) == 0x1f0000 && f3d_ver != 8) {
        int white = !gour && (*(u32 *)(edge + 0x420) & 0x01f801f8) == 0x01f801f8 && (*(unsigned short *)(edge + 0x582) & 0x1f8) == 0x1f8;
        if ((k = f3d_tiny(rt, edge, poly, height, color, depth, gour ? 2 : !white, lo)) >= 0)
            return k;
    }
    if (hand && (k = f3d_by_hand(rt, edge, poly, height, color, depth, ids, flags, flags & 0x30 ? a8 : 0, ext, lo, holes, 0)) >= 0)
        return k;
    /* opaque, with the light at its full (82% of the pixels of Mario Kart DS, 30% in Trackmania and Spirit Tracks, 2% in GTA) */
    if (!ext && (flags & 15) == 14 && f3d_white[lo] && (*(u32 *)(poly + 4) & 0x1f0000) == 0x1f0000 && (*(u32 *)(edge + 0x420) & 0x01f801f8) == 0x01f801f8 &&
        (*(unsigned short *)(edge + 0x582) & 0x1f8) == 0x1f8)
        return (holes ? f3d_hpick(1, lo) : f3d_white[lo])(rt, edge, poly, height, color, depth, 0, 0, ids);
    if (!ext && (flags & 11) == 10 && f3d_lit && (*(u32 *)(poly + 4) & 0x1f0000) == 0x1f0000) {
        f3d_lit_n++;
        if (f3d_lit == 2) {
            lit_check(rt, edge, poly, height, color, depth, ids, gour, holes, lo);
            return f3d_litpick(gour, holes, lo)(rt, edge, poly, height, color, depth, gour, 0, ids);
        }
        return f3d_litpick(gour, holes, lo)(rt, edge, poly, height, color, depth, gour, 0, ids);
    }
    if (f3d_sh && (flags & 7) == 5 && ((*(u32 *)(poly + 4) >> 4) & 3) == 3 && f3d_ver != 8)
        return f3d_shpick(poly, lo)(rt, edge, poly, height, color, depth, 0, 1, ids, 1, flags & 0x30 ? a8 : 0);
    f3d_usual_n++;
    return ext ? (holes && f3d_ver != 8 ? f3d_xhpick(lo) : lo ? f3d_xdraw1 : f3d_xdraw)(rt, edge, poly, height, color, depth, gour, alpha, ids, notex, flags & 0x30 ? a8 : 0)
               : (holes && f3d_ver != 8 ? f3d_hpick(0, lo) : lo ? f3d_draw1 : f3d_draw)(rt, edge, poly, height, color, depth, gour, alpha, ids);
}
/* -1: DraStic draws it, 0: the usual kinds, 1: the extra ones (toon, no texture, one depth) */
static int f3d_kind(u8 *rt, u8 *poly, u32 flags)
{
    u32 kind = (*(u32 *)(poly + 4) >> 4) & 3, notex = !(flags & 2);
    if (!(flags & 8)) {
        if (!f3d_zdraw[0])
            return -1;
    } else if ((flags & 0x30) && (flags & 0x30) != 0x30)
        return -1;
    if (kind == 3) {                         /* shadows: without texture, one colour, translucent */
        if ((flags & 7) != 5)
            return -1;
    } else if ((kind & 1) || (kind == 2 && notex && !(flags & 4)))
        return -1;
    if (!notex && f3d_check(rt, poly, 1))
        return -1;
    return kind >= 2 || notex || ((flags & 8) && (flags & 0x30));
}
struct hid;
static struct hid *hid_rows(u8 *rt, u8 *edge, u8 *poly, u32 scan, u32 height, u32 flags, const u32 *a8, const int lo);
static void hid_cover(struct hid *s, const u8 *edge, u32 scan, u32 height, u32 flags, const u32 *a8, const int lo);
/* all the rows of a polygon, if its kind is drawn here (the same questions as f3d_flush, which also has the test modes) */
LO_INLINE int f3d_whole(u8 *rt, u8 *edge, u8 *poly, u32 scan, u32 height, u32 flags, u32 a8, const int lo)
{
    struct hid *s;
    int ext = f3d_xdraw ? f3d_kind(rt, poly, flags) : -1;
    if (ext < 0 || ((*(u32 *)(poly + 4) >> 4) & 3) == 3)
        return 0;
    s = hid_maps ? hid_rows(rt, edge, poly, scan, height, flags, (const u32 *)a8, lo) : 0;
    if (f3d_go(rt, edge, poly, height, (u32 *)(rt + (scan << (11 - lo))), (u32 *)(rt + 0x10000 + (scan << (11 - lo))), rt + 0x20000 + (scan << (9 - lo)),
               flags, (const u32 *)a8, ext, lo, s != 0) && (*(u32 *)(poly + 4) & 0x8000))
        *(u32 *)(rt + 0x24000 + 0xc) = 1;
    if (hid_maps)
        f3d_cutp[hid_st[0].rt != rt] = 0;
    if (s)
        hid_cover(s, edge, scan, height, flags, (const u32 *)a8, lo);
    return 1;
}
LO_INLINE void f3d_flush_(u8 *rt, u8 *edge, u8 *poly, u32 scan, u32 height, u8 *buf, u32 pixels, u32 flags, u32 a8, u32 a9, const int lo)
{
    int ext = f3d_xdraw ? f3d_kind(rt, poly, flags) : -1, shadow = ((*(u32 *)(poly + 4) >> 4) & 3) == 3, alpha = flags & 1, gour = !(flags & 4), notex = !(flags & 2);
    u8 *ids = rt + 0x20000 + (scan << (9 - lo));
    if (ext < 0) {
        ((fl4_fn)(void *)(lo ? fl1_tramp : fl4_tramp))(rt, edge, poly, scan, height, buf, pixels, flags, a8, a9);
        return;
    }
    if (f3d_mode == 3 || (f3d_xsamp && (!ext || __sync_fetch_and_add(&f3d_xsn, 1) % f3d_xsamp))) {
        u32 *color = (u32 *)(rt + (scan << (11 - lo))), *depth = (u32 *)(rt + 0x10000 + (scan << (11 - lo)));
        if (shadow)
            f3d_marks(rt, edge, poly, scan, height, depth, lo);
        if (f3d_go(rt, edge, poly, height, color, depth, ids, flags, (const u32 *)a8, ext, lo, 0) && (*(u32 *)(poly + 4) & 0x8000))
            *(u32 *)(rt + 0x24000 + 0xc) = 1;
        return;
    }
    {   /* check: ours into a copy of the rows, then the original, then compare whole rows */
        u32 bytes = height << (11 - lo), i, bad = 0;
        u32 *c = (u32 *)malloc(bytes * 2 + (height << (9 - lo)) + 64), *d, *rc = (u32 *)(rt + (scan << (11 - lo))), *rd = (u32 *)(rt + 0x10000 + (scan << (11 - lo)));
        u8 *ic;
        if (!c) {
            ((fl4_fn)(void *)(lo ? fl1_tramp : fl4_tramp))(rt, edge, poly, scan, height, buf, pixels, flags, a8, a9);
            return;
        }
        d = c + (bytes >> 2);
        ic = (u8 *)(d + (bytes >> 2));
        memcpy(c, rc, bytes);
        memcpy(d, rd, bytes);
        memcpy(ic, ids, height << (9 - lo));
        u8 *i0 = (u8 *)malloc((height << (9 - lo)) * 9 + 64);
        if (i0) {
            memcpy(i0, ids, height << (9 - lo));
            memcpy(i0 + (height << (9 - lo)), rc, bytes);
            memcpy(i0 + (height << (9 - lo)) * 5, rd, bytes);
        }
        u32 st0 = *(u32 *)(rt + 0x24008), st1 = st0;
        if (shadow) {
            f3d_marks(rt, edge, poly, scan, height, d, lo);
            st1 = *(u32 *)(rt + 0x24008);
            *(u32 *)(rt + 0x24008) = st0;
        }
        f3d_go(rt, edge, poly, height, c, d, ic, flags, (const u32 *)a8, ext, lo, 0);
        ((fl4_fn)(void *)(lo ? fl1_tramp : fl4_tramp))(rt, edge, poly, scan, height, buf, pixels, flags, a8, a9);
        for (i = 0; i < (bytes >> 2); i++)
            if (c[i] != rc[i] || d[i] != rd[i]) {
                if (c[i] != rc[i]) f3d_cbad++;
                else if ((d[i] ^ rd[i]) == 0x40000000u) f3d_d30++;
                else f3d_dother++;
                if (*(u32 *)(poly + 4) & 0x8000) f3d_badfog++;
                u32 n = __sync_fetch_and_add(&f3d_log_n, 1);
                bad++;
                if (n < 8) {
                    u32 *L = f3d_log[n];
                    L[0] = i >> (9 - lo); L[1] = i & (511 >> lo); L[2] = rc[i]; L[3] = c[i]; L[4] = rd[i]; L[5] = d[i];
                    L[6] = *(u32 *)(poly + 4); L[7] = *(u32 *)poly;
                    f3d_logw[n][0] = *(s32 *)(edge + (i >> (9 - lo)) * 4); f3d_logw[n][1] = *(s32 *)(edge + 0xb0 + (i >> (9 - lo)) * 4);
                }
            }
        for (i = 0; i0 && alpha && i < (height << (9 - lo)); i++)
            if (ic[i] != ids[i]) {
                u32 n = __sync_fetch_and_add(&f3d_idn, 1), w = height << (9 - lo);
                if (n < 16) {
                    u32 *L = f3d_idlog[n];
                    L[0] = scan + (i >> (9 - lo)); L[1] = i & (511 >> lo); L[2] = i0[i]; L[3] = ids[i]; L[4] = ic[i];
                    L[5] = ((u32 *)(i0 + w))[i]; L[6] = rc[i]; L[7] = ((u32 *)(i0 + w * 5))[i]; L[8] = rd[i];
                    L[9] = *(u32 *)(poly + 4); L[10] = flags | height << 8 | ext << 16 | shadow << 17;
                    L[11] = *(unsigned short *)(edge + 1408 + (i >> (9 - lo)) * 4) | *(unsigned short *)(edge + 1584 + (i >> (9 - lo)) * 4) << 16;
                }
            }
        free(i0);
        if (alpha) {
            u32 ib = 0;
            for (i = 0; i < (height << (9 - lo)); i++)
                ib += ic[i] != ids[i];
            __sync_fetch_and_add(&f3d_aid, ib);
            __sync_fetch_and_add(&f3d_acalls, 1);
            if (bad + ib) __sync_fetch_and_add(&f3d_abadc, 1);
            __sync_fetch_and_add(&f3d_aw[(flags & 31) == 0x0b], bad);
        }
        __sync_fetch_and_add(&f3d_vcalls, 1);
        if (!(flags & 8)) {
            u32 ib = 0;
            for (i = 0; alpha && i < (height << (9 - lo)); i++)
                ib += ic[i] != ids[i];
            __sync_fetch_and_add(&f3d_zn[flags & 7][!!ext], 1);
            __sync_fetch_and_add(&f3d_zbad[flags & 7][!!ext], bad + ib);
        }
        if (ext) {
            u32 q = shadow ? 6 + !!(*(u32 *)(poly + 4) & 0x3f000000) : notex ? 0 : (flags & 0x30) ? 1 : 2 + gour + 2 * alpha, ib = st1 != *(u32 *)(rt + 0x24008);
            for (i = 0; alpha && i < (height << (9 - lo)); i++)
                ib += ic[i] != ids[i];
            __sync_fetch_and_add(&f3d_xn[q], 1);
            __sync_fetch_and_add(&f3d_xbad[q], bad + ib);
        }
        if (*(u32 *)(poly + 4) & 0x8000) __sync_fetch_and_add(&f3d_vfog, 1);
        __sync_fetch_and_add(&f3d_vrows, height);
        if (bad)
            __sync_fetch_and_add(&f3d_vbad, bad);
        free(c);
    }
}
static void f3d_flush(u8 *rt, u8 *edge, u8 *poly, u32 scan, u32 height, u8 *buf, u32 pixels, u32 flags, u32 a8, u32 a9)
{
    f3d_flush_(rt, edge, poly, scan, height, buf, pixels, flags, a8, a9, 0);
}
static void f3d_flush1(u8 *rt, u8 *edge, u8 *poly, u32 scan, u32 height, u8 *buf, u32 pixels, u32 flags, u32 a8, u32 a9)
{
    f3d_flush_(rt, edge, poly, scan, height, buf, pixels, flags, a8, a9, 1);
}

/* ------------------------------------------------------------------ 19. vertex lighting in NEON
   geometry_transform_vertexes (0x0807d72c), loop 0x0807d870-0x0807da68: for each vertex normal (10.10.10),
   normal x direction matrix (64-bit products, >> 12), then per enabled light: diffuse = max(L.N, 0),
   specular from H.N (squared, or the specular table), colors accumulated in 32 bits, >> 14 clamped to 31,
   stored as BGR555 halfwords at sp + 108. Here 4 vertices at a time, same arithmetic bit for bit.
   DSFAST_GLIGHT=0 off, 2 = check against DraStic's loop (count in the log); default on. */
#define GL_LOOP 0x0807d870u
#define GL_AFTER 0x0807da6cu
static int gl_mode = 1;
static u32 gl_orig[(GL_AFTER - GL_LOOP) / 4 + 2] __attribute__((aligned(16)));
static unsigned short gl_mine[80];
#include "light.h"
#include "arm9.h"
__attribute__((used)) static void gl_c(u8 *sp)
{
    gl_light(sp, (unsigned short *)(sp + 108));
}
__attribute__((used)) static void *gl_c_pre(u8 *sp)
{
    gl_light(sp, gl_mine);
    return gl_orig;
}
__attribute__((used)) static void gl_c_cmp(u8 *sp)
{
    u8 *g = *(u8 **)(sp + 0x10);
    u32 n = (u32)(*(u32 **)(sp + 0x44) - (u32 *)(g + 808)), i, b = 0;
    unsigned short *o = (unsigned short *)(sp + 108);
    for (i = 0; i < n; i++)
        b += o[i] != gl_mine[i];
    gl_calls++;
    gl_verts += n;
    if (b) { gl_bad++; gl_badv += b; }
}
/* the patched loop start jumps here (sp = DraStic's frame); r4-r11 are kept by the C calls, and DraStic's
   code after the loop sets every register before reading it */
__asm__(".text\n.arm\n.align 2\n"
        "gl_stub:\n  mov r0, sp\n  bl gl_c\n  ldr pc, =0x0807da6c\n.ltorg\n"
        "gl_stub_chk:\n  mov r0, sp\n  bl gl_c_pre\n  bx r0\n"
        "gl_stub_cmp:\n  mov r0, sp\n  bl gl_c_cmp\n  ldr pc, =0x0807da6c\n.ltorg\n");
extern char gl_stub[], gl_stub_chk[], gl_stub_cmp[];
static void gl_setup(void)
{
    char *e = getenv("DSFAST_GLIGHT");
    u32 *p = (u32 *)GL_LOOP, k, nw = (GL_AFTER - GL_LOOP) / 4;
    if (e)
        gl_mode = e[0] - '0';
    if (gl_mode < 1 || gl_mode > 2)
        return;
    /* the loop as in DraStic 2.5.x: ldr r3,[sp,#0x14] ... bne 0x807d870 */
    if (*(u32 *)(GL_LOOP) != 0xe59d3014u || *(u32 *)(GL_AFTER - 4) != 0x1affff80u) {
        gl_mode = -1;
        return;
    }
    if (gl_mode == 2) {   /* a copy of the original loop (all its branches are inside it), then the compare */
        for (k = 0; k < nw; k++)
            gl_orig[k] = p[k];
        gl_orig[nw] = 0xe51ff004;
        gl_orig[nw + 1] = (u32)gl_stub_cmp;
        mprotect((void *)((u32)gl_orig & ~4095u), 8192, 7);
        flush_icache(gl_orig, gl_orig + nw + 2);
        patch(GL_LOOP, gl_stub_chk);
    } else
        patch(GL_LOOP, gl_stub);
}

/* render_polygon_setup_4x hands the polygon's rows to render_polygon_flush_4x in pieces of 512 pixels at most, the size of
   its buffers. The drawing here goes row by row and needs no pieces: all the rows at once save its preparation (1 us) for
   each one: a third of the calls in GTA, more than half in Mario Kart and Spirit Tracks. Shadows stay as they were
   (their marks are kept per piece).  TEST: DSFAST_F3DW=0 off. */
#define FN_SETUP_4X 0x080702a0u
static u32 su4_tramp[4] __attribute__((aligned(16)));
static void f3d_rows(u8 *rt, u8 *edge, u8 *poly, u8 *buf, u32 scan, u32 height, u32 flags, u32 a8)
{
    if (f3d_mode == 3 && height && ((*(u32 *)(poly + 4) >> 4) & 3) != 3) {
        if (f3d_whole(rt, edge, poly, scan, height, flags, a8, 0))
            return;
    }
    ((void (*)(u8 *, u8 *, u8 *, u8 *, u32, u32, u32, u32))(void *)su4_tramp)(rt, edge, poly, buf, scan, height, flags, a8);
}

static void f3d_rows1(u8 *rt, u8 *edge, u8 *poly, u8 *buf, u32 scan, u32 height, u32 flags, u32 a8)
{
    if (height && ((*(u32 *)(poly + 4) >> 4) & 3) != 3 && f3d_whole(rt, edge, poly, scan, height, flags, a8, 1))
        return;
    ((void (*)(u8 *, u8 *, u8 *, u8 *, u32, u32, u32, u32))(void *)su1_tramp)(rt, edge, poly, buf, scan, height, flags, a8);
}

/* the next polygons of the bin: their data is asked for while the current one is drawn. r4 = index of the next one,
   r5 = the bin's list, r6 = how many (as video_3d_render_bins_4x keeps them).  TEST: DSFAST_PFP=0 off. */
static u32 pf_tramp[4] __attribute__((aligned(16)));
__attribute__((used)) static void pf_next(const u8 *poly, const u8 *verts, u32 next, const unsigned short *list, const u32 *count)
{
    u32 n = *count;
    const u8 *base, *q;
    if (next >= n)
        return;
    base = poly - 20u * list[next - 1];
    if (next + 2 < n)
        __builtin_prefetch(base + 20u * list[next + 2]);
    if (next + 1 < n) {
        q = base + 20u * list[next + 1];
        __builtin_prefetch(verts + ((u32)*(const unsigned short *)(q + 0x12) << 4));
        __builtin_prefetch(verts + ((u32)*(const unsigned short *)(q + 0x12) << 4) + 48);
        if (*(const u8 *const *)(q + 0xc))
            __builtin_prefetch(*(const u8 *const *)(q + 0xc) + 0xc);
    }
    q = *(const u8 *const *)(base + 20u * list[next] + 0xc);
    if (q)
        __builtin_prefetch(*(const u8 *const *)(q + 0x10));
}
__attribute__((naked)) static void pf_render_polygon_4x(void)
{
    __asm__("movw r12, #0x7e18\n\tmovt r12, #0x0807\n\tcmp lr, r12\n\t"
            "addne r12, r12, #0xb4\n\tcmpne lr, r12\n\t"
            "bne 1f\n\t"
            "push {r0, r1, r2, r3, r6, lr}\n\tsub sp, sp, #8\n\t"
            "str r6, [sp]\n\tmov r0, r1\n\tmov r1, r2\n\tmov r2, r4\n\tmov r3, r5\n\t"
            "bl pf_next\n\t"
            "add sp, sp, #8\n\tpop {r0, r1, r2, r3, r6, lr}\n"
            "1:\tldr r12, 2f\n\tadd r12, pc, r12\n\tbx r12\n"
            "2:\t.word pf_tramp - (1b + 12)\n");
}

static int f3d_lo_on(void) { return f3d_draw1 != 0; }
/* the edges of the polygons (dsfast_neon.S, f3d_edges.h): in one pass what DraStic does in nine. Bit by bit the same.
   TEST: DSFAST_EDGES=0 */
extern void dsfast_edge_left(void) __attribute__((visibility("hidden")));
extern void dsfast_edge_right(void) __attribute__((visibility("hidden")));
extern void dsfast_spans_stub(void) __attribute__((visibility("hidden")));
extern void f3d_edge_marks(u8 *, int, u32) __attribute__((visibility("hidden")));
static void f3d_edges_init(void)
{
    const char *e = getenv("DSFAST_EDGES");
    if (e && e[0] == '0')
        return;
    if (*(u32 *)0x08075320u != 0xebffecd1u || *(u32 *)0x08075348u != 0xebffed90u || *(u32 *)0x080754c0u != 0xeb013eb0u ||
        *(u32 *)0x080754d4u != 0xebffeffdu || *(u32 *)0x0807534cu != 0xe28a3d16u || *(u32 *)0x08075410u != 0xe28a3d16u ||
        *(u32 *)0x08075440u != 0xe1a01007u || *(u32 *)0x080714d0u != 0xe16d42f4u || *(u32 *)0x08070694u != 0xe59d70d8u)
        return;
    patch(0x0807066cu, (void *)dsfast_edge_left);
    patch(0x08070990u, (void *)dsfast_edge_right);
    patch(0x080714d0u, (void *)f3d_edge_marks);
    patch(0x0807534cu, (void *)dsfast_spans_stub);       /* the loop of the outlines and the order of the two edges together */
    *(u32 *)0x08075410u = 0xea00000au;                    /* without outlines: a loop that the next function repeats (to 0x08075440) */
    flush_icache((u32 *)0x08075410u, (u32 *)0x08075414u);
}

static void f3d_setup(void)
{
    char *e = getenv("DSFAST_FAST3D");
    if (!e || (*e != '3' && *e != '4') || *(u32 *)FN_FLUSH_4X != 0xe16d42f4u || *(u32 *)(FN_FLUSH_4X + 4) != 0xe1cd60f8u)
        return;
    f3d_mode = *e - '0';
    f3d_lev = !(getenv("DSFAST_F3DL") && getenv("DSFAST_F3DL")[0] == '0');
    f3d_fulll = !(getenv("DSFAST_WHITE") && getenv("DSFAST_WHITE")[0] == '0');
    f3d_chk_on = f3d_mode == 4;
    if (f3d_chk_on && getenv("DSFAST_F3DXS"))
        f3d_xsamp = getenv("DSFAST_F3DXS")[0] == '1' ? 16 : 5;
    {
        char *k = getenv("DSFAST_F3DV");
        if (k)
            f3d_ver = *k == '8' ? 8 : 9;
        f3d_xdraw = f3d_xpick(f3d_ver);
        f3d_draw = f3d_pick(f3d_ver);
        k = getenv("DSFAST_ALTN");
        if (k)
            alt_min = (u32)(k[0] - '0');
        k = getenv("DSFAST_TICK");
        if (k)
            tick_mode = k[0] != '0';
        if (getenv("DSFAST_TINY"))
            f3d_tn = 0;
        if (getenv("DSFAST_SHD"))
            f3d_sh = 0;
        if (getenv("DSFAST_HAND")) {
            f3d_hand = getenv("DSFAST_HAND")[0] - '0';
            f3d_hand_small = f3d_hand != 0;
        }
        k = getenv("DSFAST_LIT");            /* TEST: DSFAST_LIT=0 off, 2 check */
        f3d_lit = f3d_ver != 9 ? 0 : k ? *k - '0' : 1;
        if (!getenv("DSFAST_WHITE")) {       /* TEST: DSFAST_WHITE=0 off */
            f3d_white[0] = f3d_wpick(f3d_ver, 0);
            f3d_white[1] = f3d_wpick(f3d_ver, 1);
        }
        if (!getenv("DSFAST_F3DZ")) {
            int lo;
            for (lo = 0; lo < 2; lo++) {
                f3d_zdraw[lo] = f3d_zpick(f3d_ver, lo);
                f3d_zxdraw[lo] = f3d_zxpick(f3d_ver, lo);
            }
        }
    }
    fl4_tramp[0] = *(u32 *)FN_FLUSH_4X;          /* strd r4, r5, [sp, #-36]! */
    fl4_tramp[1] = *(u32 *)(FN_FLUSH_4X + 4);    /* strd r6, r7, [sp, #8] */
    fl4_tramp[2] = 0xe51ff004;
    fl4_tramp[3] = FN_FLUSH_4X + 8;
    mprotect((void *)((u32)fl4_tramp & ~4095u), 8192, 7);
    flush_icache(fl4_tramp, fl4_tramp + 4);
    patch(FN_FLUSH_4X, (void *)f3d_flush);
    /* low resolution, with the current version of the drawing only (modes 3 and 4) */
    if (!getenv("DSFAST_F3DLO") &&
        *(u32 *)FN_FLUSH_1X == 0xe16d42f4u && *(u32 *)(FN_FLUSH_1X + 4) == 0xe1cd60f8u &&
        *(u32 *)FN_SETUP_1X == 0xe16d42f4u && *(u32 *)(FN_SETUP_1X + 4) == 0xe1cd60f8u) {
        f3d_draw1 = f3d_pick_lo(f3d_ver);
        f3d_xdraw1 = f3d_xpick_lo(f3d_ver);
        ov_hook(fl1_tramp, FN_FLUSH_1X, (void *)f3d_flush1);
        if (f3d_mode == 3)
            ov_hook(su1_tramp, FN_SETUP_1X, (void *)f3d_rows1);
    }
    if (f3d_mode == 3 && *(u32 *)FN_SETUP_4X == 0xe16d42f4u && *(u32 *)(FN_SETUP_4X + 4) == 0xe1cd60f8u &&
        !(getenv("DSFAST_F3DW") && getenv("DSFAST_F3DW")[0] == '0')) {
        su4_tramp[0] = *(u32 *)FN_SETUP_4X;
        su4_tramp[1] = *(u32 *)(FN_SETUP_4X + 4);
        su4_tramp[2] = 0xe51ff004;
        su4_tramp[3] = FN_SETUP_4X + 8;
        mprotect((void *)((u32)su4_tramp & ~4095u), 8192, 7);
        flush_icache(su4_tramp, su4_tramp + 4);
        patch(FN_SETUP_4X, (void *)f3d_rows);
    }
    f3d_edges_init();
    if (*(u32 *)FN_RENDER_POLYGON_4X == 0xe16d42f4u && *(u32 *)(FN_RENDER_POLYGON_4X + 4) == 0xe591c008u &&
        *(u32 *)0x08077e14 == 0xebfff4a7u && *(u32 *)0x08077ec8 == 0xebfff47au &&
        !(getenv("DSFAST_PFP") && getenv("DSFAST_PFP")[0] == '0')) {
        pf_tramp[0] = *(u32 *)FN_RENDER_POLYGON_4X;
        pf_tramp[1] = *(u32 *)(FN_RENDER_POLYGON_4X + 4);
        pf_tramp[2] = 0xe51ff004;
        pf_tramp[3] = FN_RENDER_POLYGON_4X + 8;
        mprotect((void *)((u32)pf_tramp & ~4095u), 8192, 7);
        flush_icache(pf_tramp, pf_tramp + 4);
        patch(FN_RENDER_POLYGON_4X, (void *)pf_render_polygon_4x);
    }
}
static void f3d_write(void)
{
    void *f;
    u32 i;
    if (f3d_mode != 4 || !(f = log_fopen("/mnt/SDCARD/Emu/NDS/dsfast_fast3d.txt", "w")))
        return;
    log_printf(f, "draw: v%u\n", (u32)f3d_ver);
    log_printf(f, "checked %u calls, %u rows, %u differing words\n", f3d_vcalls, f3d_vrows, f3d_vbad);
    log_printf(f, "translucent: checked %u calls, %u with differences: words 0f %u 0b %u, id bytes %u\n", f3d_acalls, f3d_abadc, f3d_aw[0], f3d_aw[1], f3d_aid);
    for (i = 0; i < 16; i++)
        if (f3d_zn[i >> 1][i & 1])
            log_printf(f, "Z depth, kind %u%s: checked %u calls, different %u\n", i >> 1, i & 1 ? " extra" : "", f3d_zn[i >> 1][i & 1], f3d_zbad[i >> 1][i & 1]);
    log_printf(f, "differing words: color %u, depth only bit 30 %u, depth other %u; in fog polygons %u; fog calls checked %u\n",
               f3d_cbad, f3d_d30, f3d_dother, f3d_badfog, f3d_vfog);
    for (i = 0; i < 8 && i < f3d_log_n; i++)
        log_printf(f, "  w0 %08x dw %08x\n", f3d_logw[i][0], f3d_logw[i][1]);
    for (i = 0; i < 8 && i < f3d_log_n; i++)
        log_printf(f, "  row %u x %u: color drastic %08x ours %08x, depth drastic %08x ours %08x (attr %08x teximage %08x)\n",
                   f3d_log[i][0], f3d_log[i][1], f3d_log[i][2], f3d_log[i][3], f3d_log[i][4], f3d_log[i][5], f3d_log[i][6], f3d_log[i][7]);
    for (i = 0; i < 16 && i < f3d_idn; i++) {
        u32 *L = f3d_idlog[i];
        log_printf(f, "  id: line %u x %u: before %02x drastic %02x ours %02x; color before %08x after %08x; depth before %08x after %08x; attr %08x flags %08x span %08x\n",
                   L[0], L[1], L[2], L[3], L[4], L[5], L[6], L[7], L[8], L[9], L[10], L[11]);
    }
    log_fclose(f);
}

__asm__(
    ".syntax unified\n"
    ".arch armv7-a\n"
    ".arm\n"
    ".text\n"
    ".global dsfast_engine_b_tramp\n"
    ".hidden dsfast_engine_b_tramp\n"
    ".type dsfast_engine_b_tramp, %function\n"
    ".p2align 4\n"
"dsfast_engine_b_tramp:\n"
    "ldr     r0, [sp, #8]\n"
    "bl      dsfast_should_skip_eb\n"
    "cmp     r0, #0\n"
    "beq     .Leb_orig\n"
    "ldr     r9, [sp, #8]\n"
    "movw    r3, #44096\n"
    "movt    r3, #67\n"
    "mov     r1, #0\n"
    "mov     r2, #191\n"
    "add     r0, r9, #7616\n"
    "add     r3, r9, r3\n"
    "ldr     ip, .Leb_render2d\n"
    "blx     ip\n"
    "mov     r0, r9\n"
    "bl      dsfast_eb_events_only\n"
    "ldr     pc, .Leb_epilogue\n"
".Leb_orig:\n"
    "ldr     r9, [sp, #8]\n"
    "movw    r8, #44184\n"
    "ldr     pc, .Leb_ret\n"
    ".align 2\n"
".Leb_render2d:\n"
    ".word   0x0804f480\n"
".Leb_epilogue:\n"
    ".word   0x08035ed0\n"
".Leb_ret:\n"
    ".word   0x08035fb4\n"
    ".size dsfast_engine_b_tramp, .-dsfast_engine_b_tramp\n"

    ".data\n"
    ".align 4\n"
    ".global dsfast_next_bin\n"
    ".hidden dsfast_next_bin\n"
"dsfast_next_bin:\n"
    ".word   0\n"

    ".text\n"
    ".align 4\n"
    ".global dsfast_prep_bins_4x\n"
    ".hidden dsfast_prep_bins_4x\n"
    ".type dsfast_prep_bins_4x, %function\n"
"dsfast_prep_bins_4x:\n"
    "ldr     r3, .Lnext_bin_off\n"
".Lpic_next_bin:\n"
    "add     r3, pc, r3\n"
    "mov     r2, #0\n"
    "str     r2, [r3]\n"
    "dmb     ish\n"
    "ldr     r3, [r4, #4]\n"
    "add     r2, r5, #0x1bc000\n"
    "ldr     pc, .Lprep_ret\n"
".Lnext_bin_off:\n"
    ".word   dsfast_next_bin - (.Lpic_next_bin + 8)\n"
".Lprep_ret:\n"
    ".word   0x080785b4\n"
    ".size dsfast_prep_bins_4x, .-dsfast_prep_bins_4x\n"
);

/* ------------------------------------------------------------------ 22. ROM reads that do not stop the emulation
   (on by default since Beta 5.5, DSFAST_ASYNCROM=0 turns it off). Big games (GTA Chinatown Wars, 128 MB) do not fit in the RAM: DraStic maps the
   ROM file and every game card read that reaches a part not in memory stops the whole emulation until the SD card
   answers (1-3 ms per 32 KB, several in a row while the game streams the city: every frame with 3 or more was late).
   On a real DS the game asks the card for a block and goes on; the card answers later. Here, when the block a
   game card DMA wants is not in memory (mincore), the DMA is held (the card stays busy, as the game expects
   while it waits) and a thread on core 1 reads it from the SD card; the emulation goes on, and at the start of
   each scanline the DMA is done once the data is in memory. The thread also reads DSFAST_ROMAHEAD KB (64) past
   it, the next blocks of the same file. Held at most 250 ms; done at once before a savestate, a new command or the
   game file being closed (at exit DraStic closes the file first and the SDL layer saves the state after that: a DMA
   still held then used the closed file, crashed, and the state was lost). */
#define FN_GAMECARD_COMMAND 0x08090a3cu
#define FN_DMA_TRANSFER_GAMECARD 0x080193e8u
#define FN_EVENT_SCANLINE_START 0x08017dacu
#define FN_GAMECARD_STORE_SAVESTATE 0x080916b0u
#define FN_GAMECARD_LOAD_SAVESTATE 0x080914d0u
#define FN_RESET_GAMECARD 0x080914a8u
#define FN_GAMECARD_CLOSE 0x0809127cu
static int ar_test_held;
static u32 ar_t_cmd[4], ar_t_dma[4], ar_t_line[4], ar_t_store[4], ar_t_load[4], ar_t_reset[4], ar_t_close[4]
    __attribute__((aligned(16)));
static int ar_on;
static u32 ar_ahead = 64 * 1024;
static void *ar_dma, *ar_chan, *ar_card;     /* the held DMA (dma_transfer_gamecard's arguments) */
static volatile int ar_pending, ar_job, ar_done;
static volatile u32 ar_job_lo, ar_job_hi, ar_job_end;
static s64 ar_t0;
static u32 ar_n_held, ar_n_direct, ar_n_forced, ar_n_cmd, ar_wait_max, ar_wait_sum;
static u32 ar_hist[5];                       /* held time: <2, 2-5, 5-10, 10-20, >20 ms */
/* reads by the CPU (the game polls ROMCTRL bit 23, "data ready", and reads 0x4100010 word by word; DraStic sets the
   bit at once): when the block is not in memory, bit 23 is held clear while the thread reads it, so the game's own
   wait loop keeps polling and the emulation goes on (DSFAST_ASYNCCPU=0 turns this part off) */
static int ar_cpu_on = 1;
static volatile int ar_cpu;
static u8 *ar_cpu_card;
static u32 ar_n_cpu_direct, ar_n_cpu_held, ar_n_cpu_forced;
#define AR_PAGE 4096u

static int ar_resident(u32 lo, u32 hi)       /* all pages of [lo, hi) in memory */
{
    unsigned char v[64];
    u32 a = lo & ~(AR_PAGE - 1), n = (hi - a + AR_PAGE - 1) / AR_PAGE, i;
    if (n > 64)
        n = 64;
    if (sys3(219, (long)a, (long)(n * AR_PAGE), (long)v) != 0)
        return 1;                            /* cannot tell: read it as before */
    for (i = 0; i < n; i++)
        if (!(v[i] & 1))
            return 0;
    return 1;
}
static void *ar_thread(void *p)
{
    (void)p;
    for (;;) {
        int seen = ar_job;
        u32 a, lo = ar_job_lo, hi = ar_job_hi, end = ar_job_end;
        for (a = lo & ~(AR_PAGE - 1); a < hi; a += AR_PAGE)
            (void)*(volatile u8 *)a;         /* page fault: the kernel reads it (and read_ahead_kb more) */
        __sync_synchronize();
        ar_done = seen;
        for (; a < end && ar_job == seen; a += AR_PAGE)
            if (!ar_resident(a, a + 1))
                (void)*(volatile u8 *)a;
        while (ar_job == seen)
            futex(&ar_job, 0, seen, 0);      /* FUTEX_WAIT */
    }
    return 0;
}
static void ar_finish(void)                  /* do the held DMA now */
{
    u32 us = (u32)(mono_us() - ar_t0);
    ar_pending = 0;
    ar_wait_sum += us;
    if (us > ar_wait_max)
        ar_wait_max = us;
    ar_hist[us < 2000 ? 0 : us < 5000 ? 1 : us < 10000 ? 2 : us < 20000 ? 3 : 4]++;
    ((u32 (*)(void *, void *, void *))(void *)ar_t_dma)(ar_dma, ar_chan, ar_card);
}
static u32 dsfast_dma_transfer_gamecard(void *dma, void *chan, u8 *card)
{
    u8 *file = *(u8 **)(card + 2180);         /* nds_file: data +4, size +8 */
    u32 data = file ? *(u32 *)(file + 4) : 0, size = file ? *(u32 *)(file + 8) : 0;
    u32 addr = *(u32 *)(card + 2220), len = *(u32 *)(card + 2224) * 4;
    if (ar_pending)                          /* (not expected: the card is busy) */
        ar_finish();
    if (!data || addr >= size || len == 0 || len > size - addr || ar_resident(data + addr, data + addr + len)) {
        ar_n_direct++;
        return ((u32 (*)(void *, void *, void *))(void *)ar_t_dma)(dma, chan, card);
    }
    ar_dma = dma;
    ar_chan = chan;
    ar_card = card;
    ar_t0 = mono_us();
    ar_n_held++;
    ar_job_lo = data + addr;
    ar_job_hi = data + addr + len;
    ar_job_end = data + (addr + len + ar_ahead < size ? addr + len + ar_ahead : size);
    ar_pending = 1;
    __sync_synchronize();
    ar_job++;
    futex(&ar_job, 1, 1, 0);                 /* FUTEX_WAKE */
    return 0;
}
static void ar_cpu_release(int set)          /* end a held CPU read: give the game its "data ready" bit */
{
    u8 *c = ar_cpu_card;
    u8 *io = *(u8 **)(c + 0x888);
    ar_cpu = 0;
    if (set && *(u32 *)(c + 0x8b0) && (*(u32 *)(io + 0x1a4) & 0x80000000u))
        *(u32 *)(io + 0x1a4) |= 0x800000u;
}
static void dsfast_gamecard_command(void *card, u32 value)
{
    u8 *c = (u8 *)card;
    if (ar_pending) {
        ar_n_cmd++;
        ar_finish();
    }
    if (ar_cpu)
        ar_cpu_release(1);
    ((void (*)(void *, u32))(void *)ar_t_cmd)(card, value);
    /* a ROM read (mode 2) without DMA (the DMA hook did not hold it) */
    if (ar_cpu_on && !ar_pending && c[0x2ce8] == 2 && *(u32 *)(c + 0x8b0)) {
        u8 *file = *(u8 **)(c + 2180), *io = *(u8 **)(c + 0x888);
        u32 data = file ? *(u32 *)(file + 4) : 0, size = file ? *(u32 *)(file + 8) : 0;
        u32 addr = *(u32 *)(c + 2220), len = *(u32 *)(c + 2224) * 4;
        if (!data || addr >= size || len > size - addr || !(*(u32 *)(io + 0x1a4) & 0x800000u))
            return;
        if (ar_resident(data + addr, data + addr + len)) {
            ar_n_cpu_direct++;
            return;
        }
        *(u32 *)(io + 0x1a4) &= ~0x800000u;
        ar_cpu_card = c;
        ar_t0 = mono_us();
        ar_n_cpu_held++;
        ar_job_lo = data + addr;
        ar_job_hi = data + addr + len;
        ar_job_end = data + (addr + len + ar_ahead < size ? addr + len + ar_ahead : size);
        ar_cpu = 1;
        __sync_synchronize();
        ar_job++;
        futex(&ar_job, 1, 1, 0);                 /* FUTEX_WAKE */
    }
}
static void dsfast_event_scanline_start(void *sys, void *arg)
{
    ck_check();
    if (ar_pending && !ar_test_held && (ar_done == ar_job || mono_us() - ar_t0 > 250000)) {
        if (ar_done != ar_job)
            ar_n_forced++;
        ar_finish();
    }
    if (ar_cpu && (ar_done == ar_job || mono_us() - ar_t0 > 250000)) {
        if (ar_done != ar_job)
            ar_n_cpu_forced++;
        ar_cpu_release(1);
    }
    ((void (*)(void *, void *))(void *)ar_t_line)(sys, arg);
}
static void dsfast_gamecard_store_savestate(void *card, void *f, u32 v)
{
    if (ar_pending)
        ar_finish();
    if (ar_cpu)
        ar_cpu_release(1);
    ((void (*)(void *, void *, u32))(void *)ar_t_store)(card, f, v);
}
static void dsfast_gamecard_load_savestate(void *card, void *f, u32 v)
{
    ar_pending = 0;                          /* the state brings its own card registers */
    ar_cpu = 0;
    ((void (*)(void *, void *, u32))(void *)ar_t_load)(card, f, v);
}
static void dsfast_reset_gamecard(void *card)
{
    ar_pending = 0;
    ar_cpu = 0;
    ((void (*)(void *))(void *)ar_t_reset)(card);
}
static void dsfast_gamecard_close(void *card)
{
    int i;
    if (ar_pending)
        ar_finish();
    if (ar_cpu)
        ar_cpu_release(1);
    /* the file is about to be unmapped: give the thread an empty job and wait until it has let go of the last one */
    ar_job_lo = ar_job_hi = ar_job_end = 0;
    __sync_synchronize();
    ar_job++;
    futex(&ar_job, 1, 1, 0);                 /* FUTEX_WAKE */
    for (i = 0; i < 500 && ar_done != ar_job; i++) {
        long ts[2] = { 0, 1000000 };
        sys3(162, (long)ts, 0, 0);           /* nanosleep, 1 ms (one 10 ms tick) */
    }
    ((void (*)(void *))(void *)ar_t_close)(card);
}
static void ar_hook(u32 fn, u32 *t, void *to)
{
    t[0] = *(u32 *)fn;
    t[1] = *(u32 *)(fn + 4);
    t[2] = 0xe51ff004u;
    t[3] = fn + 8;
    mprotect((void *)((u32)t & ~4095u), 8192, 7);
    flush_icache(t, t + 4);
    patch(fn, to);
}
static void asyncrom_setup(void)
{
    const char *e = getenv("DSFAST_ASYNCROM"), *k = getenv("DSFAST_ROMAHEAD");
    unsigned long th;
    const char *ec = getenv("DSFAST_ASYNCCPU");
    if (e && e[0] == '0')
        return;
    if (ec && ec[0] == '0')
        ar_cpu_on = 0;
    /* the first two instructions of each function (copied into the trampolines: none uses the pc) */
    if (*(u32 *)FN_GAMECARD_COMMAND != 0xe16d42f0u || *(u32 *)(FN_GAMECARD_COMMAND + 4) != 0xe59058a0u ||
        *(u32 *)FN_DMA_TRANSFER_GAMECARD != 0xe16d42f4u || *(u32 *)(FN_DMA_TRANSFER_GAMECARD + 4) != 0xe592c884u ||
        *(u32 *)FN_EVENT_SCANLINE_START != 0xe16d42f0u || *(u32 *)(FN_EVENT_SCANLINE_START + 4) != 0xe1d051b4u ||
        *(u32 *)FN_GAMECARD_STORE_SAVESTATE != 0xe52d4008u || *(u32 *)(FN_GAMECARD_STORE_SAVESTATE + 4) != 0xe591c010u ||
        *(u32 *)FN_GAMECARD_LOAD_SAVESTATE != 0xe16d41f0u || *(u32 *)(FN_GAMECARD_LOAD_SAVESTATE + 4) != 0xe1a04000u ||
        *(u32 *)FN_RESET_GAMECARD != 0xf2c00010u || *(u32 *)(FN_RESET_GAMECARD + 4) != 0xe3a03000u ||
        *(u32 *)FN_GAMECARD_CLOSE != 0xe16d41f8u || *(u32 *)(FN_GAMECARD_CLOSE + 4) != 0xe2805a02u)
        return;
    if (k && *k >= '0' && *k <= '9') {
        u32 kb = 0;
        for (; *k >= '0' && *k <= '9'; k++)
            kb = kb * 10 + (u32)(*k - '0');
        ar_ahead = kb * 1024;
    }
    ar_hook(FN_DMA_TRANSFER_GAMECARD, ar_t_dma, (void *)dsfast_dma_transfer_gamecard);
    ar_hook(FN_GAMECARD_COMMAND, ar_t_cmd, (void *)dsfast_gamecard_command);
    ar_hook(FN_EVENT_SCANLINE_START, ar_t_line, (void *)dsfast_event_scanline_start);
    ar_hook(FN_GAMECARD_STORE_SAVESTATE, ar_t_store, (void *)dsfast_gamecard_store_savestate);
    ar_hook(FN_GAMECARD_LOAD_SAVESTATE, ar_t_load, (void *)dsfast_gamecard_load_savestate);
    ar_hook(FN_RESET_GAMECARD, ar_t_reset, (void *)dsfast_reset_gamecard);
    ar_hook(FN_GAMECARD_CLOSE, ar_t_close, (void *)dsfast_gamecard_close);
    pthread_create(&th, 0, ar_thread, 0);    /* placed on core 1 by pthread_create */
    ar_on = 1;
}

static void ar_write(void *f)
{
    if (!ar_on)
        return;
    log_printf(f, "ROM reads without stopping the emulation (%u KB ahead): card DMAs in memory %u, held %u (forced after 250 ms %u, "
               "done for a new command %u); held <2 ms %u, 2-5 %u, 5-10 %u, 10-20 %u, >20 %u; average %u us, worst %u ms\n",
               ar_ahead / 1024, ar_n_direct, ar_n_held, ar_n_forced, ar_n_cmd, ar_hist[0], ar_hist[1], ar_hist[2],
               ar_hist[3], ar_hist[4], ar_n_held ? ar_wait_sum / ar_n_held : 0, ar_wait_max / 1000);
    log_printf(f, "  read by the CPU: in memory %u, held %u (forced after 250 ms %u)%s\n", ar_n_cpu_direct, ar_n_cpu_held,
               ar_n_cpu_forced, ar_cpu_on ? "" : " (off: DSFAST_ASYNCCPU=0)");
}

#include "state.h"

/* Programs started by DraStic (the SDL layer runs fbset at start to choose its screen layout) inherit LD_PRELOAD and
   would load this library too. Its ioctl/usleep/pthread_create wrappers look up the real functions with dlsym, and
   a program without libdl (busybox fbset, ls) then stops with "undefined symbol: dlsym": fbset printed nothing, the
   SDL layer took the 640x480 layout on a 752x560 screen and the picture came out squashed (Mini v4 on Onion,
   launched from the main menu; from the Game Switcher LD_PRELOAD also had libpadsp.so, which brings libdl). So
   libdsfast takes itself out of LD_PRELOAD as soon as it is loaded in drastic; other entries stay. */
extern int setenv(const char *name, const char *value, int overwrite);
extern int unsetenv(const char *name);
static char preload_rest[1024];
static void drop_preload(void)
{
    static const char me[] = "libdsfast.so";
    const char *p = getenv("LD_PRELOAD");
    u32 o = 0, i;
    if (!p)
        return;
    while (*p) {
        const char *t = p;
        u32 len;
        while (*p && *p != ':' && *p != ' ')
            p++;
        len = (u32)(p - t);
        if (len) {
            int ours = len >= sizeof(me) - 1;
            for (i = 0; ours && i < sizeof(me) - 1; i++)
                if (t[len - (sizeof(me) - 1) + i] != me[i])
                    ours = 0;
            if (!ours && o + len + 2 < sizeof(preload_rest)) {
                if (o)
                    preload_rest[o++] = ':';
                for (i = 0; i < len; i++)
                    preload_rest[o++] = t[i];
            }
        }
        while (*p == ':' || *p == ' ')
            p++;
    }
    preload_rest[o] = 0;
    if (o)
        setenv("LD_PRELOAD", preload_rest, 1);
    else
        unsetenv("LD_PRELOAD");
}

__attribute__((constructor)) static void dsfast_init(void)
{
    char exe[256];
    long n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    /* act only inside the drastic executable: the programs it starts (sh...) inherit LD_PRELOAD */
    if (n < 8)
        return;
    exe[n] = 0;
    if (exe[n - 8] != '/' || exe[n - 7] != 'd' || exe[n - 6] != 'r' || exe[n - 5] != 'a' || exe[n - 4] != 's' ||
        exe[n - 3] != 't' || exe[n - 2] != 'i' || exe[n - 1] != 'c')
        return;
    drop_preload();
    /* and only with the DraStic build these addresses belong to. The first word of system_frame_sync
       (strd r4, r5, [sp, #-36]!, a common function start) appears 413 times in r2.5.0.4, so the first two words of the functions
       patched without a check of their own are compared too (render_scanline, video_3d_start_rendering,
       video_3d_finish_rendering: their trampolines copy those two words). */
    if (*(u32 *)FN_SYSTEM_FRAME_SYNC != 0xe16d42f4u || *(u32 *)(FN_SYSTEM_FRAME_SYNC + 4) != 0xe30a4e50u ||
        *(u32 *)FN_RENDER_SCANLINE != 0xe16d42f4u || *(u32 *)(FN_RENDER_SCANLINE + 4) != 0xe3025008u ||
        *(u32 *)FN_VIDEO_3D_START_RENDERING != 0xe16d42f0u ||
        *(u32 *)(FN_VIDEO_3D_START_RENDERING + 4) != 0xe1a04000u ||
        *(u32 *)FN_VIDEO_3D_FINISH_RENDERING != 0xe16d41f8u ||
        *(u32 *)(FN_VIDEO_3D_FINISH_RENDERING + 4) != 0xe30943b8u)
        return;
    active = 1;
    set_core(CORE0);   /* the emulation; threads it creates are placed in pthread_create */
    {
        const char *no_nice = getenv("DSFAST_NO_NICE");
        if (no_nice && no_nice[0] == '1')
            use_nice = 0;
        nice_tid[0] = (int)sys3(224, 0, 0, 0);   /* gettid: Main; its nice follows the resolution (nice_follow) */
    }
    if (*(u32 *)FN_GET_TICKS_US == 0xe16d40fcu)
        patch(FN_GET_TICKS_US, (void *)dsfast_get_ticks_us);
    patch(FN_SYSTEM_FRAME_SYNC, (void *)dsfast_system_frame_sync);
    {
        struct timespec ts;
        clock_gettime(1, &ts);
        start_sec = ts.tv_sec;
    }
    hide_setup();
    gt_setup();
    obj_init();
    k2_init();
    small_init();
    steal3d_setup();
    es_setup();
    sm_setup();
    split_setup();
    copy3d_setup();
    neon3d_setup();
    cap_setup();
    prof_setup();
    f3d_setup();
    if (steal3d_on)
        hid_setup();
    gl_setup();
    asyncrom_setup();
    state_setup();
    a9_setup();
    blur_setup();
    mhz_start = cpu_mhz();
}
