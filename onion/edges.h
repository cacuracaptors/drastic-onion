/* ------------------------------------------------------------------ 28. outlines only where there are any
   High-resolution 3D with edge marking: for every pixel DraStic compares the depth and the polygon with the 4 neighbours, and
   then looks its colour up in a table. Only pixels flagged by the drawing (bit 30 of the depth: the ends of a polygon's rows)
   can change. Here each row is looked at first: 16 pixels without a flag are not compared, 32 without an outline are only
   put in their two halves (even and odd columns). Same picture. DSFAST_EDGE=0 off, 2 check. */
static u32 ed_t0[4] __attribute__((aligned(16))), ed_t1[4] __attribute__((aligned(16))), ed_t2[4] __attribute__((aligned(16))), ed_t3[4] __attribute__((aligned(16)));
static int ed_mode = 1;
static volatile u32 ed_groups, ed_flag, ed_halves, ed_lines, ed_bad, ed_checked;

static inline __attribute__((always_inline)) uint8x16_t ed_near(uint8x16x4_t c, uint8x16_t id, uint8x16x4_t n)   /* this neighbour makes no outline */
{
    uint8x16_t e2 = vceqq_u8(c.val[2], n.val[2]), e1 = vceqq_u8(c.val[1], n.val[1]);
    uint8x16_t lt = vorrq_u8(vcgtq_u8(n.val[2], c.val[2]),
                             vandq_u8(e2, vorrq_u8(vcgtq_u8(n.val[1], c.val[1]), vandq_u8(e1, vcgtq_u8(n.val[0], c.val[0])))));
    return vbicq_u8(lt, vceqq_u8(id, vandq_u8(n.val[3], vdupq_n_u8(63))));
}
static inline __attribute__((always_inline)) void ed_identify(u8 *out, const u32 *up, const u32 *cur, const u32 *down, u32 border, u32 n)
{
    u32 fl[33] __attribute__((aligned(16))), k, x;
    uint8x16x4_t b;
    b.val[0] = vdupq_n_u8((u8)border);
    b.val[1] = vdupq_n_u8((u8)(border >> 8));
    b.val[2] = vdupq_n_u8((u8)(border >> 16));
    b.val[3] = vdupq_n_u8((u8)(border >> 24));
    for (k = 0; k < n / 16; k++) {
        uint32x4_t a = vorrq_u32(vorrq_u32(vld1q_u32(cur + k * 16), vld1q_u32(cur + k * 16 + 4)),
                                 vorrq_u32(vld1q_u32(cur + k * 16 + 8), vld1q_u32(cur + k * 16 + 12)));
        uint32x2_t d = vorr_u32(vget_low_u32(a), vget_high_u32(a));
        vst1_lane_u32(&fl[k], vorr_u32(d, vrev64_u32(d)), 0);
    }
    for (k = 0, x = 0; k < n / 16; k++, x += 16) {
        uint8x16x4_t c, m;
        uint8x16_t id, e;
        if (!(fl[k] & 0x40000000)) {
            vst1q_u8(out + x, vdupq_n_u8(0xff));
            continue;
        }
        c = vld4q_u8((const u8 *)(cur + x));
        id = veorq_u8(vandq_u8(c.val[3], vdupq_n_u8(0x7f)), vdupq_n_u8(0x40));
        if (x)
            m = vld4q_u8((const u8 *)(cur + x - 1));
        else {
            m.val[0] = vextq_u8(b.val[0], c.val[0], 15);
            m.val[1] = vextq_u8(b.val[1], c.val[1], 15);
            m.val[2] = vextq_u8(b.val[2], c.val[2], 15);
            m.val[3] = vextq_u8(b.val[3], c.val[3], 15);
        }
        e = ed_near(c, id, m);
        if (x + 16 < n)
            m = vld4q_u8((const u8 *)(cur + x + 1));
        else {
            m.val[0] = vextq_u8(c.val[0], b.val[0], 1);
            m.val[1] = vextq_u8(c.val[1], b.val[1], 1);
            m.val[2] = vextq_u8(c.val[2], b.val[2], 1);
            m.val[3] = vextq_u8(c.val[3], b.val[3], 1);
        }
        e = vorrq_u8(e, ed_near(c, id, m));
        e = vorrq_u8(e, ed_near(c, id, up ? vld4q_u8((const u8 *)(up + x)) : b));
        e = vorrq_u8(e, ed_near(c, id, down ? vld4q_u8((const u8 *)(down + x)) : b));
        vst1q_u8(out + x, vorrq_u8(vshrq_n_u8(id, 3), vmvnq_u8(e)));
    }
}
static inline __attribute__((always_inline)) void ed_mark(u32 *out, const u32 *px, const u8 *mask, const u8 *table)
{
    u32 has[16] __attribute__((aligned(16))), k, x;
    uint32x4_t keep = vdupq_n_u32(0x1fffffff);
    uint8x16x4_t pal;
    uint8x8x2_t t01 = {{ vld1_u8(table), vld1_u8(table + 8) }};
    uint8x8_t t2 = vld1_u8(table + 16);
    (void)pal;
    for (k = 0; k < 16; k++) {
        uint8x16_t a = vminq_u8(vld1q_u8(mask + k * 32), vld1q_u8(mask + k * 32 + 16));
        uint8x8_t d = vmin_u8(vget_low_u8(a), vget_high_u8(a));
        d = vpmin_u8(d, d);
        d = vpmin_u8(d, d);
        vst1_lane_u32(&has[k], vreinterpret_u32_u8(d), 0);
    }
    for (k = 0, x = 0; k < 16; k++, x += 32, out += 16) {
        u32 q;
        if ((has[k] & 255) > 7) {
            for (q = 0; q < 32; q += 8) {
                uint32x4x2_t w = vld2q_u32(px + x + q);
                vst1q_u32(out + q / 2, vandq_u32(w.val[0], keep));
                vst1q_u32(out + 256 + q / 2, vandq_u32(w.val[1], keep));
            }
            continue;
        }
        for (q = 0; q < 32; q += 16) {
            uint8x16x4_t c = vld4q_u8((const u8 *)(px + x + q));
            uint8x16_t m = vld1q_u8(mask + x + q);
            uint8x8x4_t e, o;
            uint8x8x2_t z;
#define ED_PLANE(i, tab) \
            z = vuzp_u8(vtbx1_u8(vget_low_u8(c.val[i]), tab, vget_low_u8(m)), vtbx1_u8(vget_high_u8(c.val[i]), tab, vget_high_u8(m))); \
            e.val[i] = z.val[0]; o.val[i] = z.val[1];
            ED_PLANE(0, t01.val[0])
            ED_PLANE(1, t01.val[1])
            ED_PLANE(2, t2)
            c.val[3] = vandq_u8(c.val[3], vdupq_n_u8(31));
            z = vuzp_u8(vget_low_u8(c.val[3]), vget_high_u8(c.val[3]));
            e.val[3] = z.val[0]; o.val[3] = z.val[1];
            vst4_u8((u8 *)(out + q / 2), e);
            vst4_u8((u8 *)(out + 256 + q / 2), o);
        }
    }
}
static void ed_cmp(const u8 *a, const u8 *b, u32 n, int index)
{
    u32 i, bad = 0;
    for (i = 0; i < n; i++)
        bad += a[i] != b[i] && (!index || a[i] < 8 || b[i] < 8);
    __sync_fetch_and_add(&ed_checked, 1);
    if (bad)
        __sync_fetch_and_add(&ed_bad, bad);
}
static void ed_count(const u32 *cur)
{
    u32 i, k, f = 0;
    for (k = 0; k < 512; k += 16) {
        for (i = 0; i < 16 && !(cur[k + i] & 0x40000000); i++)
            ;
        f += i < 16;
    }
    __sync_fetch_and_add(&ed_groups, 32);
    __sync_fetch_and_add(&ed_flag, f);
}
static void ed_identify_4x(u8 *out, const u32 *up, const u32 *cur, const u32 *down, u32 border)
{
    ed_identify(out, up, cur, down, border, 512);
    if (ed_mode == 2) {
        u8 t[528] __attribute__((aligned(16)));
        ((void (*)(u8 *, const u32 *, const u32 *, const u32 *, u32))(void *)ed_t0)(t, up, cur, down, border);
        ed_cmp(out, t, 512, 1);
        ed_count(cur);
    }
}
static void ed_identify_top_4x(u8 *out, const u32 *cur, const u32 *down, u32 border)
{
    ed_identify(out, 0, cur, down, border, 512);
    if (ed_mode == 2) {
        u8 t[528] __attribute__((aligned(16)));
        ((void (*)(u8 *, const u32 *, const u32 *, u32))(void *)ed_t1)(t, cur, down, border);
        ed_cmp(out, t, 512, 1);
    }
}
/* the last line of the screen: DraStic is given the line above first and takes it for the current one. Kept as it is. */
static void ed_identify_bottom_4x(u8 *out, const u32 *up, const u32 *cur, u32 border)
{
    ed_identify(out, cur, up, 0, border, 512);
    if (ed_mode == 2) {
        u8 t[528] __attribute__((aligned(16)));
        ((void (*)(u8 *, const u32 *, const u32 *, u32))(void *)ed_t2)(t, up, cur, border);
        ed_cmp(out, t, 512, 1);
    }
}
static void ed_mark_4x(u32 *out, const u32 *px, const u8 *mask, const u8 *table)
{
    if (ed_mode == 2) {
        u32 t[520] __attribute__((aligned(16))), k, i;
        ((void (*)(u32 *, const u32 *, const u8 *, const u8 *))(void *)ed_t3)(t, px, mask, table);
        for (k = 0; k < 512; k += 32) {
            for (i = 0; i < 32 && mask[k + i] > 7; i++)
                ;
            __sync_fetch_and_add(&ed_halves, 1);
            __sync_fetch_and_add(&ed_lines, i < 32);
        }
        ed_mark(out, px, mask, table);
        ed_cmp((u8 *)out, (u8 *)t, 2048, 0);
        return;
    }
    ed_mark(out, px, mask, table);
}
static void ov_hook(u32 *tramp, u32 at, void *to);
static void ed_setup(void)
{
    static const u32 at[4] = { 0x080c5658u, 0x080c59f8u, 0x080c5d98u, 0x080c55a0u };
    static void *const fn[4] = { (void *)ed_identify_4x, (void *)ed_identify_top_4x, (void *)ed_identify_bottom_4x, (void *)ed_mark_4x };
    const char *e = getenv("DSFAST_EDGE");
    u32 i;
    if (e)
        ed_mode = e[0] - '0';
    if (!ed_mode)
        return;
    for (i = 0; i < 4; i++) {
        u32 *p = (u32 *)at[i], *t = i == 0 ? ed_t0 : i == 1 ? ed_t1 : i == 2 ? ed_t2 : ed_t3;
        if (p[0] == 0xe51ff004u) {                /* replaced already (dsfast_neon.S): take its place */
            t[0] = 0xe51ff004u;
            t[1] = p[1];
            mprotect((void *)((u32)t & ~4095u), 8192, 7);
            flush_icache(t, t + 2);
            patch(at[i], fn[i]);
        } else if (p[1] == (i == 3 ? 0xed2d8b08u : 0xed2d8b10u))   /* push {..., lr}; vpush {d8-d15} ({d8-d11}) */
            ov_hook(t, at[i], fn[i]);
    }
}
static void ed_write(void *f)
{
    if (ed_mode == 2)
        log_printf(f, "outlines: checked %u rows, different bytes %u; 16 pixels with a flag %u of %u; 32 with an outline %u of %u\n",
                   ed_checked, ed_bad, ed_flag, ed_groups, ed_lines, ed_halves);
}
