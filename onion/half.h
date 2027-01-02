/* ------------------------------------------------------------------ 31. the strips of the 3D in two halves
   Each of the two 3D threads draws in 144 KB of its own (colour 64, depth 64, polygon ids 16), and the L2 cache, shared, has 256:
   they take it from each other (one thread drawing all the strips needed 12.5% less processor time in TrackMania, 4% in
   Ultimate Spider-Man). Here the polygons of a strip are gone through twice, for its 16 upper rows and for the 16 lower ones, so
   that each thread has half of that in use. The edges are calculated for the whole strip both times: the same numbers, the same
   picture. STUDY: DSFAST_HALF=1 on, 2 compare. */
static int half_mode;
static u8 *half_rt[2];
static int half_on[2], half_now[2];
static u32 half_bins, half_chk, half_bad, half_px;
static inline int half_q(const u8 *rt) { return half_rt[1] == rt; }
static void half_fill(u32 *p, u32 v, u32 n)
{
    uint32x4x2_t q;
    q.val[0] = q.val[1] = vdupq_n_u32(v);
    for (; n; n -= 16, p += 16) {
        vst1q_u32_x2(p, q);
        vst1q_u32_x2(p + 8, q);
    }
}
__attribute__((used)) static void half_clear(u8 *rt, const u8 *regs)
{
    int q = half_q(rt);
    u32 n = half_rt[q] == rt && half_on[q] ? 8192 : 16384;
    half_fill((u32 *)rt, *(const u32 *)(regs + 72), n);
    half_fill((u32 *)(rt + 0x10000), *(const u32 *)(regs + 76), n);
}
/* the end of one of the two lists of the strip: again, for the lower half? */
__attribute__((used)) static int half_next(u8 *rt, int second)
{
    int q = half_q(rt);
    if (half_rt[q] != rt || !half_on[q])
        return 0;
    half_now[q] ^= 1;
    if (half_now[q] && !second) {
        const u8 *regs = *(u8 **)(rt + 0x24000) + 0x34d000;
        half_fill((u32 *)rt + 8192, *(const u32 *)(regs + 72), 8192);
        half_fill((u32 *)(rt + 0x10000) + 8192, *(const u32 *)(regs + 76), 8192);
    }
    return half_now[q];
}
__asm__(".text\n.arm\n.align 2\n"
        "half_loop1:\n ldr r3, [r6]\n cmp r4, r3\n ldrcc pc, =0x08077de0\n mov r0, r10\n mov r1, #0\n bl half_next\n cmp r0, #0\n"
        " movne r4, #0\n ldrne pc, =0x08077de0\n ldr pc, =0x08077e24\n.ltorg\n"
        "half_loop2:\n ldr r3, [r6]\n cmp r4, r3\n ldrcc pc, =0x08077e90\n mov r0, r10\n mov r1, #1\n bl half_next\n cmp r0, #0\n"
        " movne r4, #0\n ldrne pc, =0x08077e90\n ldr pc, =0x08077ed8\n.ltorg\n"
        "half_clr:\n ldr r0, [sp, #36]\n mov r1, r4\n bl half_clear\n ldr pc, =0x08077d94\n.ltorg\n");
extern char half_loop1[], half_loop2[], half_clr[];
/* nothing of this polygon in the half being drawn? */
static inline int half_out(const u8 *rt, const u8 *poly, const u8 *verts, u32 min_y)
{
    int q = half_q(rt);
    u32 n, lo = 0xffff, hi = 0, y;
    const u8 *v;
    if (half_rt[q] != rt || !half_on[q])
        return 0;
    /* (the vertices: DraStic's table of their order is not needed, only the rows) */
    v = verts + ((u32)*(const unsigned short *)(poly + 0x12) << 4);
    for (n = poly[8] & 15; n; n--, v += 16) {
        y = *(const unsigned short *)(v + 6);
        if (y < lo) lo = y;
        if (y > hi) hi = y;
    }
    return half_now[q] ? hi <= min_y + 16 : lo >= min_y + 16;
}
/* the rows of the polygon that are in this half */
static inline u32 half_cut(const u8 *rt, u8 **edge, u32 *scan, u32 height)
{
    int q = half_q(rt);
    u32 e = *scan + height;
    if (half_rt[q] != rt || !half_on[q])
        return height;
    if (!half_now[q])
        return *scan >= 16 ? 0 : (e > 16 ? 16 : e) - *scan;
    if (e <= 16)
        return 0;
    if (*scan < 16) {
        *edge += (16 - *scan) * 4;
        *scan = 16;
    }
    return e - *scan;
}
/* the upright rectangles go to DraStic's drawing by another way, and a picture behind the 3D has its own clearing: strips with them as
   always; also the ones with few polygons */
static int half_good(u8 *rt, u32 bin)
{
    u8 *v = *(u8 **)(rt + 0x24000), *g = *(u8 **)(rt + 0x24004);
    u32 k, i, sel = g[0x9a88] ^ 1u;
    if (*(u32 *)(v + 0x34d040) & 0x4000)
        return 0;
    for (k = 0; k < 2; k++) {
        const unsigned short *l = (const unsigned short *)(v + (k ? 0x28fcf0 : 0x283cc0) + bin * 0x1004);
        u32 n = *(const u32 *)((const u8 *)l + 0x1000);
        const u8 *p = g + sel * 0xa004 + (k ? 0x4daac : 0x39aa4);
        if (n > 2048 || (!k && n < 8))
            return 0;
        for (i = 0; i < n; i++)
            if (p[l[i] * 20u + 9] & 0x40)
                return 0;
    }
    return 1;
}
static void half_draw(u8 *rt, u32 bin, void (*orig)(u8 *))
{
    static u32 keep[2][0x8000];
    int q = half_rt[0] == rt || !half_rt[0] ? 0 : 1;
    half_rt[q] = rt;
    half_now[q] = 0;
    if (half_mode == 2) {
        half_on[q] = 0;
        hid_draw(rt, bin, orig, 0);
        memcpy(keep[q], rt, 0x20000);
    }
    half_on[q] = half_good(rt, bin);
    __sync_fetch_and_add(&half_bins, half_on[q]);
    hid_draw(rt, bin, orig, 0);
    if (half_mode == 2 && half_on[q]) {
        u32 i, bad = 0;
        for (i = 0; i < 0x8000; i++)
            bad += keep[q][i] != ((u32 *)rt)[i];
        __sync_fetch_and_add(&half_chk, 1);
        __sync_fetch_and_add(&half_bad, bad != 0);
        __sync_fetch_and_add(&half_px, bad);
    }
    half_on[q] = 0;
}
static void half_setup(void)
{
    const char *e = getenv("DSFAST_HALF");
    if (!e || !(e[0] == '1' || e[0] == '2') || *(u32 *)0x08077e18u != 0xe5963000u || *(u32 *)0x08077ecc != 0xe5963000u ||
        *(u32 *)0x08078064u != 0xe5941048u)
        return;
    half_mode = e[0] - '0';
    patch(0x08077e18u, half_loop1);
    patch(0x08077eccu, half_loop2);
    patch(0x08078064u, half_clr);
}
static void half_write(void *f)
{
    if (half_mode)
        log_printf(f, "strips in two halves: %u; checked %u, different %u (%u words)\n", half_bins, half_chk, half_bad, half_px);
}
