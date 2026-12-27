/* ------------------------------------------------------------------ 21. finding the translated code of a jump
   Jumps to an address known only at run time look in a small cache inside the CPU state (1024 entries, one per slot);
   when it is not there, cpu_block_lookup_base reads a 512 KB table that is never in the caches: that single load was
   1.7% of the emulation thread. Here a compact table (4096 entries, 32 KB, main RAM code only) is asked first. It is
   emptied where DraStic empties its small cache (cpu_block_flush and reset_cpu_block, the only 2 places).
   DSFAST_BLK=0 off, 2 = every answer is compared with DraStic's. */
#define FN_BLOCK_LOOKUP 0x08026940u
#define FN_BLOCK_FLUSH  0x08027344u
#define FN_BLOCK_RESET  0x08028598u
HIDDEN u32 dsfast_blk_t[8192] __attribute__((aligned(64)));   /* tag, code */
HIDDEN u32 dsfast_blk_n[4] __attribute__((aligned(16)));      /* found, not found */
HIDDEN u32 dsfast_blk_tramp[4] __attribute__((aligned(16)));
static u32 blk_flush_tramp[4] __attribute__((aligned(16))), blk_reset_tramp[4] __attribute__((aligned(16)));
HIDDEN extern u32 dsfast_blk_lookup(u8 *cpu, u32 pc);
__asm__(
"   .text\n   .arm\n   .p2align 4\n"
"   .hidden dsfast_blk_lookup\n   .hidden dsfast_blk_t\n   .hidden dsfast_blk_n\n   .hidden dsfast_blk_tramp\n"
"   .global dsfast_blk_lookup\n   .type dsfast_blk_lookup, %function\ndsfast_blk_lookup:\n"
"   lsr r2, r1, #24\n"
"   add r3, r0, #0x2100\n"
"   cmp r2, #2\n"
"   ldr ip, 8f\n"
"   bne 5f\n"
"   ldrb r3, [r3, #4]\n"                /* which CPU */
"   eor r2, r1, r1, lsr #13\n"
"1: add ip, pc, ip\n"
"   ubfx r2, r2, #1, #12\n"
"   add ip, ip, r2, lsl #3\n"
"   orr r3, r1, r3, lsl #28\n"
"   ldr r2, [ip]\n"
"   cmp r2, r3\n"
"   bne 4f\n"
"   ldr r2, [ip, #4]\n"
"   ubfx r3, r1, #2, #10\n"             /* the small cache, as DraStic does */
"   add r3, r0, r3, lsl #2\n"
"   add ip, r3, #4096\n"
"   str r1, [r3, #128]\n"
"   str r2, [ip, #128]\n"
"   ldr r3, 9f\n"
"2: add r3, pc, r3\n"
"   ldr r1, [r3]\n"
"   mov r0, r2\n"
"   add r1, r1, #1\n"
"   str r1, [r3]\n"
"   bx lr\n"
"4: push {r3, r4, ip, lr}\n"
"   ldr r2, 9f+4\n"
"3: add r2, pc, r2\n"
"   blx r2\n"
"   pop {r3, r4, ip, lr}\n"
"   str r3, [ip]\n"
"   str r0, [ip, #4]\n"
"   ldr r3, 9f+8\n"
"6: add r3, pc, r3\n"
"   ldr r1, [r3, #4]\n"
"   add r1, r1, #1\n"
"   str r1, [r3, #4]\n"
"   bx lr\n"
"5: ldr r2, 9f+12\n"
"7: add r2, pc, r2\n"
"   bx r2\n"
"   .p2align 2\n"
"8: .word dsfast_blk_t - (1b + 8)\n"
"9: .word dsfast_blk_n - (2b + 8)\n"
"   .word dsfast_blk_tramp - (3b + 8)\n"
"   .word dsfast_blk_n - (6b + 8)\n"
"   .word dsfast_blk_tramp - (7b + 8)\n"
);
#define BLK_ORIG ((u32 (*)(u8 *, u32))(void *)dsfast_blk_tramp)
/* mode 2 */
static u32 blk_check(u8 *cpu, u32 pc)
{
    u32 tag = pc | (u32)cpu[0x2104] << 28, i = ((pc ^ (pc >> 13)) >> 1 & 4095) * 2, had, r;
    if (pc >> 24 != 2)
        return BLK_ORIG(cpu, pc);
    had = dsfast_blk_t[i] == tag ? dsfast_blk_t[i + 1] : 0;
    r = BLK_ORIG(cpu, pc);
    dsfast_blk_n[!had]++;
    if (had && had != r)
        blk_bad++;
    dsfast_blk_t[i] = tag;
    dsfast_blk_t[i + 1] = r;
    return r;
}
static void blk_empty(void)
{
    u32 i;
    for (i = 0; i < 8192; i += 4)
        vst1q_u32(dsfast_blk_t + i, vdupq_n_u32(0));
}
static void blk_flush(u8 *cpu, u32 pc)
{
    blk_empty();
    blk_flushes++;
    ((void (*)(u8 *, u32))(void *)blk_flush_tramp)(cpu, pc);
}
static void blk_reset(u8 *cpu)
{
    blk_empty();
    ((void (*)(u8 *))(void *)blk_reset_tramp)(cpu);
}
static void blk_tramp(u32 *t, u32 fn)
{
    t[0] = *(u32 *)fn;
    t[1] = *(u32 *)(fn + 4);
    t[2] = 0xe51ff004;
    t[3] = fn + 8;
    mprotect((void *)((u32)t & ~4095u), 8192, 7);
    flush_icache(t, t + 4);
}
static void blk_init(void)
{
    const char *e = getenv("DSFAST_BLK");
    if (e)
        blk_mode = e[0] - '0';
    if (!blk_mode)
        return;
    if (*(u32 *)FN_BLOCK_LOOKUP != 0xe16d42f4u || *(u32 *)(FN_BLOCK_LOOKUP + 4) != 0xe3510402u ||
        *(u32 *)FN_BLOCK_FLUSH != 0xe3022008u || *(u32 *)(FN_BLOCK_FLUSH + 4) != 0xe16d42f4u ||
        *(u32 *)FN_BLOCK_RESET != 0xe16d41f8u || *(u32 *)(FN_BLOCK_RESET + 4) != 0xe2804a02u) {
        blk_mode = 0;
        return;
    }
    blk_tramp(dsfast_blk_tramp, FN_BLOCK_LOOKUP);
    blk_tramp(blk_flush_tramp, FN_BLOCK_FLUSH);
    blk_tramp(blk_reset_tramp, FN_BLOCK_RESET);
    patch(FN_BLOCK_FLUSH, (void *)blk_flush);
    patch(FN_BLOCK_RESET, (void *)blk_reset);
    patch(FN_BLOCK_LOOKUP, blk_mode == 2 ? (void *)blk_check : (void *)dsfast_blk_lookup);
}
