/* ------------------------------------------------------------------ 48. the emulated ARM9 as slow as the game expects
   Zelda Phantom Hourglass and Spirit Tracks make a 3D picture every 2 frames on a DS that is fast enough. In DraStic each
   picture came after 2, 2, 2, 2 and 3 frames, over and over: 27 pictures a second, and 5 jerks a second that no work on the
   screen's side can hide. DraStic's count of the cycles of each instruction is low (no waits for the memory), and its
   author raised it by hand for some games (apply_cycle_adjustment_hacks). Here the cost of the ARM9's instructions is
   multiplied, for the games of the table only. Measured (recorded play, pictures every 2 frames): Phantom Hourglass from
   200%, Spirit Tracks from 250-300%; cheaper than DraStic's: Spirit Tracks 20 pictures a second. With an even rhythm the
   30-fps pairs work too: less time per frame.
   TEST: DSFAST_ARM9=percent, for any game (100 = DraStic's). */
#define FN_CYCLES_ADD 0x080b7f30u
static u32 a9_env, a9_code, a9_scale = 256, a9_last;
static const struct { u32 code; u32 pct; } a9_games[] = {
    { 'A' | 'Z' << 8 | 'E' << 16, 300 },   /* The Legend of Zelda: Phantom Hourglass */
    { 'B' | 'K' << 8 | 'I' << 16, 300 },   /* The Legend of Zelda: Spirit Tracks */
};
/* when a block of the game's code is translated: acc = cycles so far, cyc = of this instruction (with
   DraStic's own addition), sys = DraStic's system + 0x2aea000 */
__attribute__((used)) static u32 a9_add(u32 acc, u32 cyc, u32 ins, u32 sys)
{
    u32 code = *(u32 *)(sys - 0x2aea000u + 0xa34u) & 0xffffff, i;      /* of the game in the slot */
    if (code != a9_code) {
        a9_code = code;
        a9_scale = 256;
        for (i = 0; i < sizeof a9_games / sizeof a9_games[0]; i++)
            if (a9_games[i].code == code)
                a9_scale = a9_games[i].pct * 256 / 100;
        if (a9_env)
            a9_scale = a9_env * 256 / 100;
    }
    a9_last = a9_scale;
    if (a9_scale == 256)
        return acc + cyc;
    /* the fraction is rounded by the place of the instruction: right on average and always the same */
    return acc + ((cyc * a9_scale + (((ins >> 2) * 2654435761u) >> 24)) >> 8);
}
__attribute__((naked)) static void a9_stub(void)       /* r0 cycles so far, r1 this one's, r2 DraStic's own, r3 system, r4 instruction */
{
    __asm__("add r1, r1, r2\n\tmov r2, r4\n\tbl a9_add\n\tmov r2, r0\n\tmovw r12, #0x7f38\n\tmovt r12, #0x080b\n\tbx r12\n");
}
static void a9_setup(void)
{
    const char *e = getenv("DSFAST_ARM9");
    if (*(u32 *)FN_CYCLES_ADD != 0xe0822000u || *(u32 *)(FN_CYCLES_ADD + 4) != 0xe0822001u)
        return;
    while (e && *e >= '0' && *e <= '9')
        a9_env = a9_env * 10 + (u32)(*e++ - '0');
    patch(FN_CYCLES_ADD, (void *)a9_stub);
}
static void a9_write(void *f)
{
    if (a9_last && a9_last != 256)
        log_printf(f, "cost of the ARM9's instructions: %u%%\n", a9_last * 100 / 256);
}
