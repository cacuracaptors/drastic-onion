/* ------------------------------------------------------------------ 48. the emulated ARM9 as slow as the game expects
   Zelda Phantom Hourglass and Spirit Tracks make a 3D picture every 2 frames, but in DraStic each one came after 2, 2, 2, 2
   and 3 frames, over and over: 27 pictures a second, and 5 jerks a second that no work on the screen's side can hide.
   DraStic's count of the cycles of the instructions is low (no waits for the memory), and its author raised it by hand for
   some games (apply_cycle_adjustment_hacks). With the ARM9 3 times slower both games make a picture every 2 frames, and the
   30-fps pairs work too: less time per frame. (Twice is enough for Phantom Hourglass, 2.5 times for Spirit Tracks; a faster
   ARM9 makes Spirit Tracks go down to 20 pictures a second.)
   Not always: the opening of Spirit Tracks goes at 60 and needs all of it (99 -> 90% of the speed with a third). So it is
   slow only while the game goes 2, 2, 2, 2, 3, and back as soon as pictures come every frame or too many take 3.
   How: the ARM9 gets a part of the cycles of each time slice (recompiler_entry_direct); everything else in the DS keeps
   its time. TEST: DSFAST_ARM9=0 never, or percent: always that slow, in any game. */
#define FN_ARM9_SLICE 0x080ab17cu
static struct { u32 part, rest; } a9_run __attribute__((used)) = { 65536, 0 };   /* part of the cycles, in 1/65536 */
static int a9_mode, a9_on, a9_slow;      /* a9_mode: 0 off, 1 the games of the list, 2 always */
static u32 a9_part = 65536 / 3, a9_iv, a9_hist[16], a9_hn, a9_rest = 120, a9_back, a9_since, a9_frames, a9_all, a9_ups, a9_heavy, a9_hurry, a9_uneven, a9_pics;
/* r0 = the cycles of the slice, sl = what the ARM9 has left, r4 = the system. The flags of the addition are used later */
__attribute__((naked)) static void a9_slice(void)
{
    __asm__("str r0, [r4, #16]\n\t"
            "ldr r1, 9f\n"
            "8:\tadd r1, pc, r1\n\t"
            "ldr r2, [r1]\n\t"
            "ldr r3, [r1, #4]\n\t"
            "mla r3, r0, r2, r3\n\t"
            "uxth r2, r3\n\t"
            "str r2, [r1, #4]\n\t"
            "lsr r3, r3, #16\n\t"
            "adds sl, sl, r3\n\t"
            "ldr pc, 7f\n"
            "7:\t.word 0x080ab184\n"
            "9:\t.word a9_run - (8b + 8)\n");
}
static void a9_set(int slow)
{
    a9_slow = slow;
    a9_since = a9_hn = 0;
    a9_run.part = slow ? a9_part : 65536;
}
/* every frame: did the game make a 3D picture? */
static void a9_follow(void *sys, int made)
{
    u32 code, i, ones = 0, threes = 0, n;
    if (a9_mode != 1 || !sys)
        return;
    code = *(u32 *)((u8 *)sys + 0xa34) & 0xffffff;
    a9_on = code == ('A' | 'Z' << 8 | 'E' << 16) || code == ('B' | 'K' << 8 | 'I' << 16);
    if (!a9_on && a9_slow)
        a9_set(0);
    a9_all++;
    a9_frames += (u32)a9_slow;
    if (a9_since < 0xffff)
        a9_since++;
    a9_iv++;
    if (!made) {
        /* late already (something is being loaded, a speech balloon appears): all of the ARM9 until the picture is there */
        if (a9_slow && a9_iv >= 2 && a9_run.part != 65536) {
            a9_run.part = 65536;
            a9_hurry++;
        }
        return;
    }
    if (a9_slow)
        a9_run.part = a9_part;
    a9_hist[a9_hn++ & 15] = a9_iv;
    a9_iv = 0;
    n = a9_hn < 16 ? a9_hn : 16;
    for (i = 0; i < n; i++) {
        ones += a9_hist[i] == 1;
        threes += a9_hist[i] >= 3;
    }
    if (!a9_slow) {
        if (!a9_on) {                           /* any other game: only noted in the log, to find those that need it */
            a9_uneven += n == 16 && !ones && threes >= 2 && threes <= 5;
            a9_pics++;
        } else if (n == 16 && !ones && threes >= 2 && threes <= 5 && a9_since > a9_back) {
            a9_set(1);
            a9_ups++;
        }
    } else if (ones >= 2) {                     /* 60 pictures a second: another kind of scene */
        a9_set(0);
        a9_back = 0;
    } else if (threes >= 5) {                   /* too slow for this scene */
        a9_back = a9_since > 1200 ? a9_rest : a9_back ? a9_back < 1800 ? a9_back * 2 : 3600 : a9_rest;
        a9_set(0);
        a9_heavy++;
    }
}
static void a9_setup(void)
{
    const char *e = getenv("DSFAST_ARM9");
    u32 v = 0;
    if (*(u32 *)FN_ARM9_SLICE != 0xe5840010u || *(u32 *)(FN_ARM9_SLICE + 4) != 0xe09aa000u)
        return;
    a9_mode = 1;
    if (e) {
        while (*e >= '0' && *e <= '9')
            v = v * 10 + (u32)(*e++ - '0');
        if (!v) {
            a9_mode = 0;
            return;
        }
        a9_mode = 2;
        a9_run.part = 6553600 / v;
    }
    patch(FN_ARM9_SLICE, (void *)a9_slice);
}
static void a9_write(void *f)
{
    if (a9_frames || a9_on || a9_mode == 2)
        log_printf(f, "slower ARM9: mode %d, %u of %u frames, %u times, too slow for the scene %u, late pictures hurried %u\n", a9_mode, a9_frames, a9_all, a9_ups, a9_heavy, a9_hurry);
    else if (a9_pics)
        log_printf(f, "3D pictures that came after 2, 2, 2, 2 and 3 frames (would a slower ARM9 help?): %u of %u\n", a9_uneven, a9_pics);
}
