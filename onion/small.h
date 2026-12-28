/* ------------------------------------------------------------------ 23. Two small things done the long way
   - spu_adpcm_decode_block (8 samples of a compressed sound) works bit by bit, with up to 5 branches per sample that
     depend on the sound itself. Here a table of 89 x 16 words (6 KB, built once from DraStic's own tables) gives for
     each step and 4-bit code what to add and the next step.
   - memory_divide (the DS's divider, written to by the games' maths) made every division twice, once for the result
     and once for the remainder, with libgcc's software routines. Here once, with the processor's own division; a
     divisor of more than 32 bits still goes to DraStic.
   Same results bit for bit (bench/small_test.c: compared with DraStic's functions).  DSFAST_SMALL=0: off. */
#define FN_ADPCM_BLOCK   0x0808d268u
#define FN_MEMORY_DIVIDE 0x08010a54u
#define ADPCM_STEPS      0x0815a600u   /* 89 s16, then 8 s8 (what each code adds to the step) at +0xb8 */
static s32 adpcm_tab[89 * 16];
static u32 adpcm_tramp[4] __attribute__((aligned(16))), div_tramp[4] __attribute__((aligned(16)));

static void adpcm_table(const short *steps, const signed char *add)
{
    int i, n;
    for (i = 0; i <= 88; i++)
        for (n = 0; n < 16; n++) {
            s32 st = steps[i], d = (st >> 3) + ((n & 1) ? st >> 2 : 0) + ((n & 2) ? st >> 1 : 0) + ((n & 4) ? st : 0);
            int nx = i + add[n & 7];
            /* (DraStic adds where the DS subtracts: the wave upside down, the same to the ear; kept) */
            nx = nx < 0 ? 0 : nx > 88 ? 88 : nx;
            adpcm_tab[i * 16 + n] = (s32)((u32)((n & 8) ? d : -d) << 11) | nx << 4;
        }
}
/* called from DraStic's sound mixer in assembly, which keeps values in the NEON registers: none is used here */
__attribute__((target("no-neon"))) static void adpcm_block(u8 *ch)
{
    u32 pos = *(u32 *)(ch + 0x90), st = ch[0xb4], d, k;
    s32 s = *(short *)(ch + 0xae);
    short *out = (short *)ch + (pos & 63);
    if (st > 88 || s == -32768) {
        ((void (*)(u8 *))(void *)adpcm_tramp)(ch);
        return;
    }
    d = *(u32 *)(*(u8 **)(ch + 0x98) + (pos >> 1));
    *(u32 *)(ch + 0x90) = pos + 8;
    st <<= 4;
    for (k = 0; k < 8; k++) {
        s32 e = adpcm_tab[st + (d & 15)];
        d >>= 4;
        s += e >> 11;
        st = (u32)e & 0x7f0;
        __asm__("ssat %0, #16, %0\n\tcmn %0, #32768\n\tit eq\n\taddeq %0, %0, #1" : "+r"(s) : : "cc");   /* -32767..32767 */
        out[k] = (short)s;
    }
    *(short *)(ch + 0xae) = (short)s;
    ch[0xb4] = (u8)(st >> 4);
}

/* (hi:lo) / v with hi < v: two steps of 16 bits (Knuth D) */
static inline u32 div_step(u32 hi, u32 lo, u32 v, u32 *rem)
{
    u32 s = (u32)__builtin_clz(v), vh, vl, un, u1, u0, q1, q0, r;
    v <<= s;
    un = s ? hi << s | lo >> (32 - s) : hi;
    lo <<= s;
    vh = v >> 16; vl = v & 0xffff; u1 = lo >> 16; u0 = lo & 0xffff;
    q1 = un / vh; r = un - q1 * vh;
    while (q1 >> 16 || q1 * vl > (r << 16 | u1)) {
        q1--; r += vh;
        if (r >> 16)
            break;
    }
    un = (un << 16 | u1) - q1 * v;
    q0 = un / vh; r = un - q0 * vh;
    while (q0 >> 16 || q0 * vl > (r << 16 | u0)) {
        q0--; r += vh;
        if (r >> 16)
            break;
    }
    *rem = ((un << 16 | u0) - q0 * v) >> s;
    return q1 << 16 | q0;
}
static void mem_divide(u8 *m)
{
    u8 *io = m + 0x1b000;
    u32 mode = *(unsigned short *)(io + 0x2c0) & 3;
    s64 n, d, q, r;
    if (!mode) {
        n = *(s32 *)(io + 0x2d0);
        d = *(s32 *)(io + 0x2d8);
    } else {
        n = *(s64 *)(io + 0x2d0);
        d = mode == 1 ? (s64)*(s32 *)(io + 0x2d8) : *(s64 *)(io + 0x2d8);
    }
    if (!d || d != (s32)d) {
        ((void (*)(u8 *))(void *)div_tramp)(m);
        return;
    }
    m[0xfc81c] = 1;
    if (n == (s32)n) {
        s32 a = (s32)n, b = (s32)d, c;
        if (b == -1) {
            q = mode ? -n : (s64)(s32)(0u - (u32)a);
            r = 0;
        } else {
            c = a / b;
            q = c;
            r = a - c * b;
        }
    } else {
        u64 un = n < 0 ? 0 - (u64)n : (u64)n;
        u32 v = d < 0 ? 0u - (u32)d : (u32)d, hi = (u32)(un >> 32), qh = 0, ql, rem;
        if (hi >= v) {
            qh = hi / v;
            hi -= qh * v;
        }
        ql = div_step(hi, (u32)un, v, &rem);
        q = (s64)((u64)qh << 32 | ql);
        if ((n ^ d) < 0)
            q = (s64)(0 - (u64)q);
        r = n < 0 ? -(s64)rem : (s64)rem;
    }
    *(s64 *)(io + 0x2e0) = q;
    *(s64 *)(io + 0x2e8) = r;
}
#ifndef SMALL_TEST
static void small_init(void)
{
    static const struct { u32 at, w0, w1; u32 *tramp; void *fn; } T[2] = {
        { FN_ADPCM_BLOCK, 0xe5903090u, 0xe16d41f8u, adpcm_tramp, (void *)adpcm_block },
        { FN_MEMORY_DIVIDE, 0xe16d42f0u, 0xe2804a1bu, div_tramp, (void *)mem_divide },
    };
    const char *e = getenv("DSFAST_SMALL");
    int i;
    if (e && e[0] == '0')
        return;
    if (*(u32 *)ADPCM_STEPS != 0x00080007u || *(u32 *)(ADPCM_STEPS + 0xb8) != 0xffffffffu)
        return;
    adpcm_table((const short *)ADPCM_STEPS, (const signed char *)ADPCM_STEPS + 0xb8);
    for (i = 0; i < 2; i++) {
        u32 *t = T[i].tramp;
        if (*(u32 *)T[i].at != T[i].w0 || *(u32 *)(T[i].at + 4) != T[i].w1)
            continue;
        t[0] = T[i].w0;
        t[1] = T[i].w1;
        t[2] = 0xe51ff004;             /* ldr pc, [pc, #-4] */
        t[3] = T[i].at + 8;
        mprotect((void *)((u32)t & ~4095u), 8192, 7);
        flush_icache(t, t + 4);
        patch(T[i].at, T[i].fn);
    }
}
#endif
