/* ------------------------------------------------------------------ 5. sound at the pace it is played
   DraStic's sound (44100 Hz stereo s16) goes through snd_pcm_writei of the SDL layer's own ALSA replacement, one write
   for each emulated frame. The sound chip plays 44100 frames per real second, whatever the game does: when the game
   makes less (59.67 Hz limiter: 0.55% less; a heavy stretch: much less) the chip ran dry, which is a click each time.
   Here the sound still to be played (in the chip, asked from the driver, and on its way to it) is kept near S_TARGET:
   - slowly, by linear interpolation, within +-1%;
   - when the next write could come too late (the longest time between the last ones), a piece of the last sound, 5 to 18 ms, is played once more. The length is the one
     where the wave repeats itself best and the seams are crossfaded, so the pitch stays the same;
   - over S_HIGH (the game catching up) a piece is left out in the same way; over S_MAX (fast forward) whole writes. */
typedef long snd_sframes;

static snd_sframes (*real_writei)(void *pcm, const void *buf, unsigned long n);
#define S_HIST   1024
#define S_ROOM   8192
#define S_SEAM   256
#define S_TARGET ((s32)s_blk + 2700)     /* 79 ms */
#define S_SPARE  ((s32)s_blk + 32)       /* 18 ms: a block on its way to the chip */
#define S_HIGH   (S_TARGET + 2700)       /* 140 ms */
#define S_MAX    15000     /* 340 ms */
static volatile u32 s_blk = 768;            /* frames sent to the chip at a time (alsa/main.c) */
static short s_buf[2 * (S_HIST + S_ROOM)];      /* the last sound sent, then the sound of this write */
static short s_out[2 * (S_ROOM + 2 * S_HIST)];
static short s_gap[2 * S_SEAM];                 /* what would have followed, when writes are left out */
static short a_last[2];
static u32 a_pos;          /* position between a_last and the next input frame, 1/65536 */
static s64 a_tlast;
static u32 s_avg;          /* frames still to be played before each write, average * 16 */
static u32 s_iv;           /* the longest time between the last writes, frames * 16, going down slowly */
static int s_left;         /* writes left out in a row */
/* written by the sound thread (MI_AO_SendFrame), read by the emulation: s_seq is odd while they change */
static volatile u32 s_seq, s_sent, s_end;       /* frames sent to the chip, time when it will have played them (us) */
static volatile u32 s_put;                      /* frames written */
static u32 s_dry_n, s_dry_us, s_dry_max, s_more_n, s_more, s_less_n, s_less, s_skip_n, s_calls, s_lev_sum;

/* the SDL layer's ALSA replacement hands the sound to the chip here */
int MI_AO_SendFrame(int dev, int chn, void *frame, int ms)
{
    static int (*real)(int, int, void *, int), (*state)(int, int, u32 *);
    static u32 started;
    u32 st[3] = { 0, 0, 0 }, len = *(u32 *)((u8 *)frame + 84) / 4, now, end;
    int r;
    if (!real) {
        state = (int (*)(int, int, u32 *))dlsym((void *)0, "MI_AO_QueryChnStat");
        real = (int (*)(int, int, void *, int))dlsym(RTLD_NEXT, "MI_AO_SendFrame");
    }
    now = (u32)mono_us();
    end = s_end;
    s_blk = len;
    if (state && state(dev, chn, st) == 0) {
        u32 busy = st[2] / 4;                    /* total, free, busy: bytes */
        if (busy <= 16 && started && (u32)((u32)a_tlast - now + 80000) < 160000 && (s32)(now - end) > 0) {
            u32 d = now - end;
            s_dry_n++;
            s_dry_us += d;
            if (d > s_dry_max)
                s_dry_max = d;
        }
        end = now + busy * 10000 / 441;
    } else if (!started || (s32)(end - now) < 0)
        end = now;
    started = s_put != 0;
    r = real(dev, chn, frame, ms);
    s_seq++;
    __sync_synchronize();
    s_end = end + len * 10000 / 441;
    if (started)                                 /* (the silence sent at the start was not written) */
        s_sent += len;
    __sync_synchronize();
    s_seq++;
    return r;
}

/* frames that are still to be played */
static s32 s_level(u32 now)
{
    u32 q, sent, end, n;
    for (n = 0; n < 100; n++) {
        q = s_seq;
        __sync_synchronize();
        sent = s_sent;
        end = s_end;
        __sync_synchronize();
        if (!(q & 1) && q == s_seq)
            break;
    }
    {
        s32 chip = (s32)(end - now);
        return (s32)(s_put - sent) + (chip > 0 ? chip * 441 / 10000 : 0);
    }
}

/* The distance (lo..hi frames, before p for dir -1, after it for 1) where the sound looks most like the one at p */
static u32 s_alike(const short *p, int dir, u32 lo, u32 hi)
{
    static float m[(S_HIST + 2048) / 4];
    float best = -1e30f;
    u32 i, k, lag, at = 0, n = S_SEAM / 4, top = (hi - lo) / 4, cnt = top + n;
    float a[S_SEAM / 4];
    const short *q = dir < 0 ? p - 2 * hi : p + 2 * lo;     /* m: from the farthest one (or the nearest) on */
    for (i = 0; i < n; i++) {
        s32 s = 0;
        for (k = 0; k < 8; k++)
            s += p[i * 8 + k];
        a[i] = (float)s;
    }
    for (i = 0; i < cnt; i++) {
        s32 s = 0;
        for (k = 0; k < 8; k++)
            s += q[i * 8 + k];
        m[i] = (float)s;
    }
    for (lag = 0; lag < top; lag++) {
        float c = 0, e = 1, v;
        for (i = 0; i < n; i++) {
            c += a[i] * m[lag + i];
            e += m[lag + i] * m[lag + i];
        }
        v = c < 0 ? -c * c / e : c * c / e;
        if (v > best) {
            best = v;
            at = lag;
        }
    }
    at = dir < 0 ? hi - at * 4 : lo + at * 4;
    {   /* to the frame, around it */
        u32 from = at > lo + 3 ? at - 3 : lo, to = at + 3 < hi ? at + 3 : hi;
        best = -1e30f;
        for (lag = from; lag <= to; lag++) {
            const short *y = dir < 0 ? p - 2 * lag : p + 2 * lag;
            float c = 0, e = 1, v;
            for (i = 0; i < S_SEAM; i++) {
                float s = (float)(p[2 * i] + p[2 * i + 1]), t = (float)(y[2 * i] + y[2 * i + 1]);
                c += s * t;
                e += t * t;
            }
            v = c < 0 ? -c * c / e : c * c / e;
            if (v > best) {
                best = v;
                at = lag;
            }
        }
    }
    return at;
}
static void s_seam(short *o, const short *from, const short *to)
{
    s32 i;
    for (i = 0; i < S_SEAM; i++) {
        o[2 * i] = (short)((from[2 * i] * (S_SEAM - i) + to[2 * i] * i) >> 8);
        o[2 * i + 1] = (short)((from[2 * i + 1] * (S_SEAM - i) + to[2 * i + 1] * i) >> 8);
    }
}
static void s_copy(short *o, const short *f, u32 frames)
{
    u32 i;
    for (i = 0; i < 2 * frames; i++)
        o[i] = f[i];
}
/* n frames at s_buf + 2 * S_HIST -> s_out, with a piece more (want > 0) or less (want < 0); returns the frames there */
static u32 s_fit(u32 n, s32 want)
{
    const short *p = s_buf + 2 * S_HIST;
    u32 t;
    if (want > 0) {
        t = want > 440 ? s_alike(p, -1, 440, 800) : s_alike(p, -1, 220, 620);
        s_seam(s_out, p, p - 2 * t);
        s_copy(s_out + 2 * S_SEAM, p - 2 * t + 2 * S_SEAM, n + t - S_SEAM);
        s_more_n++;
        s_more += t;
        return n + t;
    }
    t = n - S_SEAM < 480 ? n - S_SEAM : 480;
    t = s_alike(p, 1, 160, t);
    s_seam(s_out, p, p + 2 * t);
    s_copy(s_out + 2 * S_SEAM, p + 2 * t + 2 * S_SEAM, n - t - S_SEAM);
    s_less_n++;
    s_less += t;
    return n - t;
}

snd_sframes snd_pcm_writei(void *pcm, const void *buffer, unsigned long size)
{
    const short *in = (const short *)buffer;
    short *cur = s_buf + 2 * S_HIST, *out = cur;
    s64 now;
    s32 level, ratio_q16;
    u32 step, n = 0, i;
    if (!real_writei)
        real_writei = (snd_sframes (*)(void *, const void *, unsigned long))dlsym(RTLD_NEXT, "snd_pcm_writei");
    if (!active || size < 2 || size > 4096)
        return real_writei(pcm, buffer, size);
    now = mono_us();
    level = s_level((u32)now);
    if (!a_tlast || now - a_tlast > 80000) {     /* start, or sound was stopped (menu, loading, savestate) */
        a_last[0] = in[0];
        a_last[1] = in[1];
        a_pos = 0;
        s_left = 0;
        s_avg = S_TARGET * 16;
        for (i = 0; i < 2 * S_HIST; i++)
            s_buf[i] = 0;
        if (level < S_TARGET) {                  /* silence first, so that there is something to spare from the start */
            u32 k = (u32)(S_TARGET - level);
            for (i = 0; i < 2 * k; i++)
                s_out[i] = 0;
            real_writei(pcm, s_out, k);
            s_put += k;
            level = S_TARGET;
        }
        s_calls--;
    }
    else {
        u32 iv = (u32)(now - a_tlast) * 7 / 10;  /* (44.1 / 1000 * 16) */
        s_iv = iv > s_iv ? iv : s_iv - (s_iv >> 5);
    }
    a_tlast = now;
    s_calls++;
    if (s_calls) {
        s_lev_sum += (u32)(level > 0 ? level : 0) >> 4;
        s_avg += (u32)(level > 0 ? level : 0) - (s_avg >> 4);
    }
    /* output frames per input frame: 1 + correction for the level over ~2 s, at most +-1% */
    ratio_q16 = 65536 + (S_TARGET - (s32)(s_avg >> 4)) * 743 / 1000;
    if (ratio_q16 > 66191)
        ratio_q16 = 66191;
    if (ratio_q16 < 64881)
        ratio_q16 = 64881;
    step = 0xffffffffu / (u32)ratio_q16;   /* input advance per output frame, 1/65536 */
    /* linear interpolation between a_last (input index -1) and in[0..size-1] */
    for (;;) {
        u32 idx = a_pos >> 16, f = a_pos & 0xffff;
        s32 l0, r0, l1, r1;
        if (idx >= size)
            break;
        if (idx == 0) {
            l0 = a_last[0]; r0 = a_last[1];
        } else {
            l0 = in[2 * (idx - 1)]; r0 = in[2 * (idx - 1) + 1];
        }
        l1 = in[2 * idx]; r1 = in[2 * idx + 1];
        if (n >= S_ROOM)
            break;
        cur[2 * n] = (short)(l0 + (((l1 - l0) * (s32)f) >> 16));
        cur[2 * n + 1] = (short)(r0 + (((r1 - r0) * (s32)f) >> 16));
        n++;
        a_pos += step;
    }
    a_pos -= size << 16;
    a_last[0] = in[2 * (size - 1)];
    a_last[1] = in[2 * (size - 1) + 1];
    if (n >= S_SEAM + 200) {
        if (level > S_MAX) {                     /* far too much (fast forward): this write is left out */
            if (!s_left++)
                s_copy(s_gap, cur, S_SEAM);
            s_skip_n++;
            return (snd_sframes)size;
        }
        if (s_left) {
            s_left = 0;
            s_seam(cur, s_gap, cur);
        } else if (level < (s32)(s_iv >> 4) + S_SPARE) {
            n = s_fit(n, S_TARGET - level);
            out = s_out;
        } else if (level > S_HIGH) {
            n = s_fit(n, -1);
            out = s_out;
        }
    }
    if (n) {
        real_writei(pcm, out, n);
        s_put += n;
        if (n >= S_HIST)
            s_copy(s_buf, out + 2 * (n - S_HIST), S_HIST);
        else {                                   /* (forwards: the two pieces never overlap the wrong way) */
            s_copy(s_buf, s_buf + 2 * n, S_HIST - n);
            s_copy(s_buf + 2 * (S_HIST - n), out, n);
        }
    }
    return (snd_sframes)size;
}
