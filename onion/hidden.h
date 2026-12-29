/* ------------------------------------------------------------------ 28. polygons behind what is already drawn
   (Regis' idea.) Per bin (32 lines) of the high-resolution 3D: a map with the farthest depth of each 16x2 pixels, brought up to
   date every few polygons and only where something was drawn. A polygon farther than all the cells it touches cannot
   show: it is left out whole, before its edges are calculated.
   Many games draw from the back to the front (Spirit Tracks: 40% of the polygons end up covered, only 5% are behind what
   is already there). So the opaque polygons of the bin are drawn in the opposite order, and on a tie the later one wins
   (nearer OR equal): the one that wins is the same as before, so is the picture. The ones with a test of their own (depth
   "equal", decal, shadow) or drawn by DraStic keep their place: only the runs between them are turned round.
   TEST: DSFAST_HID=0 off, 2 check; DSFAST_HIDK=n polygons between two updates of the map (0: no map); DSFAST_REV=0 same order. */
#include <arm_neon.h>
#define HID_GAP(w) (((w) >> 9) + 0x200)      /* rounding of the depth along edges and rows; the "equal" test's 0x100 */
static u32 pf_tramp[4];
static u32 hid_tramp[4] __attribute__((aligned(16)));
static int hid_on, hid_k = 8, hid_rev = 1;
extern u8 *f3d_le_rt[2] __attribute__((visibility("hidden")));
struct hbox { s32 x0, x1, y0, y1; u32 w0; };
struct hid { u8 *rt, *op0, *op1; int off; u32 n, dirty_y0, dirty_y1, dirty_x0, dirty_x1, seen, skip, scans, cells; u32 far_[16][32]; };
static struct hid hid_st[2];
static u32 hid_chk, hid_mism, hid_px;
static struct hid *hid_slot(u8 *rt)          /* each of the two 3D threads has its own render target */
{
    if (hid_st[0].rt == rt || __sync_bool_compare_and_swap(&hid_st[0].rt, (u8 *)0, rt))
        return &hid_st[0];
    hid_st[1].rt = rt;
    return &hid_st[1];
}
static int hid_fixed(const u8 *p)            /* must keep its place */
{
    u32 a = *(const u32 *)(p + 4), w, h;
    const u8 *tc = *(u8 *const *)(p + 0xc);
    if ((a & 0x4010) || !tc)
        return 1;
    w = *(const unsigned short *)(tc + 0x24);
    h = *(const unsigned short *)(tc + 0x26);
    return !w || !h || (w & (w - 1)) || (h & (h - 1));
}
static void hid_turn(struct hid *s, u8 *rt, u32 bin)
{
    u8 *v = *(u8 **)(rt + 0x24000), *g = *(u8 **)(rt + 0x24004);
    unsigned short *l = (unsigned short *)(v + 0x283cc0 + bin * 0x1004);
    u32 n = *(u32 *)((u8 *)l + 0x1000), i, j;
    s->op0 = g + (g[0x9a88] ^ 1u) * 0xa004 + 0x39aa4;
    s->op1 = s->op0 + 2048 * 20;
    if (n > 2048)
        return;
    for (i = 0; i < n; i = j + 1) {
        u32 a, b;
        for (j = i; j < n && !hid_fixed(s->op0 + (u32)l[j] * 20); j++)
            ;
        if (hid_rev == 2) {                  /* TEST: by distance (ties not kept) */
            static u32 key[2][2048];
            u32 *k = key[s - hid_st];
            const u8 *verts = g + (g[0x9a88] ^ 1u) * 0x18004 + 0x9a9c;
            for (a = i; a < j; a++) {
                const u8 *p = s->op0 + (u32)l[a] * 20, *q = verts + (u32)*(const unsigned short *)(p + 18) * 16;
                u32 m = *(const u32 *)(p + 8) & 15, w = 0xffffffffu;
                unsigned short t = l[a];
                for (b = 0; b < m; b++, q += 16)
                    if (*(const u32 *)q < w)
                        w = *(const u32 *)q;
                for (b = a; b > i && k[b - 1] > w; b--) {
                    k[b] = k[b - 1];
                    l[b] = l[b - 1];
                }
                k[b] = w;
                l[b] = t;
            }
            continue;
        }
        for (a = i, b = j; a + 1 < b; a++) {
            unsigned short t = l[a];
            l[a] = l[--b];
            l[b] = t;
        }
    }
}
static void hid_begin(u8 *rt, int off)
{
    struct hid *s = hid_slot(rt);
    u32 i;
    s->off = off;
    s->n = 0;
    s->dirty_y0 = s->dirty_x0 = 99;
    s->dirty_y1 = s->dirty_x1 = 0;
    for (i = 0; i < 512; i += 4)
        vst1q_u32(&s->far_[0][0] + i, vdupq_n_u32(0xffffffffu));
}
static void hid_scan(struct hid *s)
{
    uint32x4_t m24 = vdupq_n_u32(0xffffff);
    u32 y, x;
    for (y = s->dirty_y0; y <= s->dirty_y1; y++) {
        const u32 *d = (const u32 *)(s->rt + 0x10000) + y * 1024;
        for (x = s->dirty_x0; x <= s->dirty_x1; x++) {
            const u32 *a = d + x * 16, *b = a + 512;
            uint32x4_t m = vmaxq_u32(vmaxq_u32(vandq_u32(vld1q_u32(a), m24), vandq_u32(vld1q_u32(a + 4), m24)),
                                     vmaxq_u32(vandq_u32(vld1q_u32(a + 8), m24), vandq_u32(vld1q_u32(a + 12), m24)));
            uint32x2_t p;
            m = vmaxq_u32(m, vmaxq_u32(vmaxq_u32(vandq_u32(vld1q_u32(b), m24), vandq_u32(vld1q_u32(b + 4), m24)),
                                       vmaxq_u32(vandq_u32(vld1q_u32(b + 8), m24), vandq_u32(vld1q_u32(b + 12), m24))));
            p = vpmax_u32(vget_low_u32(m), vget_high_u32(m));
            vst1_lane_u32(&s->far_[y][x], vpmax_u32(p, p), 0);
        }
    }
    s->cells += (s->dirty_y1 - s->dirty_y0 + 1) * (s->dirty_x1 - s->dirty_x0 + 1);
    s->dirty_y0 = s->dirty_x0 = 99;
    s->dirty_y1 = s->dirty_x1 = 0;
    s->n = 0;
    s->scans++;
}
typedef void (*rp4_fn)(u8 *, u8 *, u8 *, u32, u32);
static void hid_render_polygon_4x(u8 *rt, u8 *poly, u8 *verts, u32 min_y, u32 max_y)
{
    struct hid *s = hid_st[0].rt == rt ? &hid_st[0] : &hid_st[1];
    if (s->rt == rt && !s->off) {
        if (hid_rev)
            f3d_le_rt[s - hid_st] = poly >= s->op0 && poly < s->op1 ? rt : 0;
    }
    if (s->rt == rt && !s->off && hid_k) {
        u32 i, n = *(const u32 *)(poly + 8) & 15, a = *(const u32 *)(poly + 4);
        const u8 *v = verts + (u32)*(const unsigned short *)(poly + 18) * 16;
        u32 x0 = 0xffff, x1 = 0, y0 = 0xffff, y1 = 0, w = 0xffffffffu, x, y;
        for (i = 0; i < n; i++, v += 16) {
            u32 vw = *(const u32 *)v, vx = *(const unsigned short *)(v + 4), vy = *(const unsigned short *)(v + 6);
            if (vx < x0) x0 = vx;
            if (vx > x1) x1 = vx;
            if (vy < y0) y0 = vy;
            if (vy > y1) y1 = vy;
            if (vw < w) w = vw;
        }
        x0 = x0 > 511 ? 31 : x0 >> 4;
        x1 = x1 > 511 ? 31 : x1 >> 4;
        y0 = y0 < min_y ? 0 : (y0 - min_y) >> 1;
        y1 = y1 < min_y ? 0 : (y1 - min_y) >> 1;
        if (y0 > 15) y0 = 15;
        if (y1 > 15) y1 = 15;
        s->seen++;
        if (s->n >= (u32)hid_k && s->dirty_y0 <= s->dirty_y1)
            hid_scan(s);
        if ((poly[9] & 8) && ((a >> 4) & 3) != 3) {          /* w-buffer, not a shadow */
            w = w > HID_GAP(w) ? w - HID_GAP(w) : 0;
            for (y = y0; y <= y1; y++)
                for (x = x0; x <= x1; x++)
                    if (s->far_[y][x] > w)
                        goto draw;
            s->skip++;
            return;
        }
draw:
        s->n++;
        if (y0 < s->dirty_y0) s->dirty_y0 = y0;
        if (y1 > s->dirty_y1) s->dirty_y1 = y1;
        if (x0 < s->dirty_x0) s->dirty_x0 = x0;
        if (x1 > s->dirty_x1) s->dirty_x1 = x1;
    }
    ((rp4_fn)(void *)hid_tramp)(rt, poly, verts, min_y, max_y);
}
/* DSFAST_HID=2 (check): the bin is drawn as before, then with this, and the two are compared */
static void hid_draw(u8 *rt, u32 bin, void (*orig)(u8 *))
{
    struct hid *s = hid_slot(rt);
    hid_begin(rt, 0);
    if (hid_rev)
        hid_turn(s, rt, bin);
    orig(rt);
    s->off = 1;
    f3d_le_rt[s - hid_st] = 0;
}
static void hid_check(u8 *rt, u32 bin, void (*orig)(u8 *))
{
    static u32 keep[2][3 * 32 * 512];
    u32 *k = keep[hid_slot(rt) == &hid_st[1]], *c = (u32 *)rt, i, bad = 0;
    hid_begin(rt, 1);
    orig(rt);
    memcpy(k, c, 0x10000);
    memcpy(k + 0x4000, c + 0x4000, 0x10000);
    hid_draw(rt, bin, orig);
    for (i = 0; i < 0x8000; i++)
        bad += c[i] != k[i];
    __sync_fetch_and_add(&hid_chk, 1);
    if (bad) {
        __sync_fetch_and_add(&hid_mism, 1);
        __sync_fetch_and_add(&hid_px, bad);
    }
}
static void hid_setup(void)                  /* after f3d_setup: takes its place in the call */
{
    const char *e = getenv("DSFAST_HID"), *k = getenv("DSFAST_HIDK");
    if ((e && *e == '0') || pf_tramp[0] != 0xe16d42f4u || pf_tramp[1] != 0xe591c008u)
        return;
    if (getenv("DSFAST_REV"))
        hid_rev = getenv("DSFAST_REV")[0] - '0';
    if (k)
        for (hid_k = 0; *k >= '0' && *k <= '9'; k++)
            hid_k = hid_k * 10 + *k - '0';
    memcpy(hid_tramp, pf_tramp, 16);
    mprotect((void *)((u32)hid_tramp & ~4095u), 8192, 7);
    flush_icache(hid_tramp, hid_tramp + 4);
    pf_tramp[0] = 0xe51ff004u;
    pf_tramp[1] = (u32)hid_render_polygon_4x;
    flush_icache(pf_tramp, pf_tramp + 4);
    hid_on = e && *e == '2' ? 2 : 1;
}
static void hid_write(void *f)
{
    if (hid_on)
        log_printf(f, "polygons behind what is drawn: %u of %u left out; map: %u updates, %u cells; checked %u bins, different %u (%u words)\n",
                   hid_st[0].skip + hid_st[1].skip, hid_st[0].seen + hid_st[1].seen, hid_st[0].scans + hid_st[1].scans,
                   hid_st[0].cells + hid_st[1].cells, hid_chk, hid_mism, hid_px);
}
