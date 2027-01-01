/* ------------------------------------------------------------------ 28. the nearest first, and what is behind not at all
   (Regis' idea.) DraStic draws the opaque polygons of each bin (32 lines) by their height on the screen: in Spirit Tracks 40%
   of them end up covered, but only 5% are behind something that is already there when their turn comes. Here each bin's opaque
   polygons are put from the nearest to the farthest, and a map with the farthest depth of each 16x2 pixels is brought up to date
   every few polygons, only where something was drawn: a polygon farther than all the cells it touches is left out whole,
   before its edges are calculated.
   The picture is the same, ties included (on a tie the earlier polygon stays). Two polygons can tie only if they touch on the
   screen and their depths meet. When the later one of such a pair goes first, the earlier one is drawn with "nearer or equal"
   and wins the ties it won before; that works only if the earlier one has no such pair with one still before it, and then
   nothing passes ahead of it. Polygons with a test of their own (depth "equal", decal, shadow) or drawn by DraStic keep
   their place, and nothing crosses them.
   Where little is covered (GTA, Mario Kart DS: 5%) this costs more than it saves (1 ms per picture). So it is timed: of 8 pictures
   two are drawn with it, two without, and again (in pairs: with 3D on both screens they take turns); the next 64 are drawn the way
   that took less.
   TEST: DSFAST_HID=0 off, 2 check, 3 always on; DSFAST_HIDK=n polygons between two updates of the map (0: no map). */
#include <arm_neon.h>
#define HID_GAP(w) (((w) >> 9) + 0x200)      /* rounding of the depth along edges and rows; the "equal" test's 0x100 */
#define HID_TIE(w) (((w) >> 13) + 16)        /* the same, for two depths that come out equal */
#define HID_MAX 512                          /* longer lists are left as they are */
extern u8 *f3d_le_rt[2] __attribute__((visibility("hidden")));
static u32 pf_tramp[4];
static int f3d_lo_on(void);
static u32 hid_tramp[4] __attribute__((aligned(16))), hid1_tramp[4] __attribute__((aligned(16))), hid1_bins[4] __attribute__((aligned(16)));
static int hid_on, hid_k = 1 << 30, hid_use, hid_edges = 1;
static u32 hid_bins, hid_us[2], hid_drawn, hid_yes, hid_no;
static u32 thread_us(void);
struct hbox { unsigned short x0, x1, y0, y1; u32 w0, w1; };
struct hid {
    u8 *rt, *op0;
    int off, map, lo, any;                             /* lo: low resolution (rows of 256, 16 lines, cells of 8x2) */
    u32 n, dirty_y0, dirty_y1, dirty_x0, dirty_x1, seen, skip, scans, cells, moved, held, lists, rows, rout;
    u32 far_[16][32];
    struct hbox bx[HID_MAX];
    unsigned short at[2048];                 /* polygon -> its box */
    u8 le[2048];                             /* by polygon: 1 "nearer or equal", 2 nothing may pass it */
};
static struct hid hid_st[2];
static u32 hid_chk, hid_mism, hid_px, hid_ex[8][8];   /* (the check: the first pixels that differ) */
static struct hid *hid_slot(u8 *rt)          /* each of the two 3D threads has its own render target */
{
    if (hid_st[0].rt == rt || __sync_bool_compare_and_swap(&hid_st[0].rt, (u8 *)0, rt))
        return &hid_st[0];
    hid_st[1].rt = rt;
    return &hid_st[1];
}
static inline __attribute__((always_inline)) void hid_box(const u8 *p, const u8 *verts, struct hbox *b)
{
    u32 i, n = *(const u32 *)(p + 8) & 15, x0 = 0xffff, x1 = 0, y0 = 0xffff, y1 = 0, w0 = 0xffffffffu, w1 = 0;
    const u8 *v = verts + (u32)*(const unsigned short *)(p + 18) * 16;
    const int z = !(p[9] & 8);               /* depth by Z, not by W */
    for (i = 0; i < n; i++, v += 16) {
        u32 w = z ? (u32)*(const unsigned short *)(v + 8) << 9 : *(const u32 *)v, x = *(const unsigned short *)(v + 4), y = *(const unsigned short *)(v + 6);
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
        if (w < w0) w0 = w;
        if (w > w1) w1 = w;
    }
    b->x0 = x0; b->x1 = x1; b->y0 = y0; b->y1 = y1;
    b->w0 = w0; b->w1 = w1;
}
static int hid_fixed(const u8 *p)            /* must keep its place */
{
    u32 a = *(const u32 *)(p + 4), w, h;
    const u8 *tc = *(u8 *const *)(p + 0xc);
    if ((a & 0x4010) || (p[9] & 0x40))       /* (0x40: upright rectangles, drawn by DraStic without the usual steps) */
        return 1;
    if (!tc)
        return (a & 0x20) != 0;
    w = *(const unsigned short *)(tc + 0x24);
    h = *(const unsigned short *)(tc + 0x26);
    return !w || !h || (w & (w - 1)) || (h & (h - 1));
}
/* the list of the bin from the nearest to the farthest */
static void hid_sort(struct hid *s, u8 *rt, u32 bin)
{
    struct hbox *bx = s->bx;
    unsigned short ord[HID_MAX], tmp[HID_MAX];   /* places in the list, sorted */
    u8 flag[HID_MAX];
    u8 *v = *(u8 **)(rt + 0x24000), *g = *(u8 **)(rt + 0x24004);
    unsigned short *l = (unsigned short *)(v + 0x283cc0 + bin * 0x1004);
    u32 n = *(u32 *)((u8 *)l + 0x1000), i, start = 0, sel = g[0x9a88] ^ 1u;
    const u8 *verts = g + sel * 0x18004 + 0x9a9c;
    s->op0 = g + sel * 0xa004 + 0x39aa4;
    s->lists = n <= HID_MAX;
    if (n > HID_MAX)
        return;
    for (i = 0; i < n; i++) {
        const u8 *p = s->op0 + (u32)l[i] * 20;
        struct hbox *a = &bx[i];
        u32 k, top;
        hid_box(p, verts, a);
        s->at[l[i] & 2047] = i;
        flag[i] = 0;
        ord[i] = i;
        if (hid_fixed(p)) {
            start = i + 1;
            continue;
        }
        for (k = i; k > start; k--) {        /* passes the farther ones */
            u32 q = ord[k - 1];
            const struct hbox *b = &bx[q];
            if (b->w0 <= a->w0)
                break;
            if (b->w0 <= a->w1 + HID_TIE(a->w1) && b->x0 <= a->x1 + 1 && a->x0 <= b->x1 + 1 && b->y0 <= a->y1 + 1 && a->y0 <= b->y1 + 1) {
                if (flag[q] & 2) {
                    s->held++;
                    break;
                }
                flag[q] |= 1;
            }
            ord[k] = q;
        }
        ord[k] = i;
        s->moved += k != i;
        for (top = k; top > 0; top--) {      /* does it meet one that stays before it? (also those that keep their place) */
            const struct hbox *b = &bx[ord[top - 1]];
            if (b->w0 <= a->w1 + HID_TIE(a->w1) && a->w0 <= b->w1 + HID_TIE(b->w1) &&
                b->x0 <= a->x1 + 1 && a->x0 <= b->x1 + 1 && b->y0 <= a->y1 + 1 && a->y0 <= b->y1 + 1) {
                flag[i] |= 2;
                break;
            }
        }
    }
    for (i = 0; i < n; i++)
        tmp[i] = l[i];
    for (i = 0; i < n; i++) {
        l[i] = tmp[ord[i]];
        s->le[tmp[ord[i]] & 2047] = flag[ord[i]] & 1;
    }
}
static void hid_scan(struct hid *s)
{
    uint32x4_t m24 = vdupq_n_u32(0xffffff);
    u32 y, x;
    if (s->lo)
        for (y = s->dirty_y0; y <= s->dirty_y1; y++) {
            const u32 *d = (const u32 *)(s->rt + 0x10000) + y * 512;
            for (x = s->dirty_x0; x <= s->dirty_x1; x++) {
                const u32 *a = d + x * 8, *b = a + 256;
                uint32x4_t m = vmaxq_u32(vmaxq_u32(vandq_u32(vld1q_u32(a), m24), vandq_u32(vld1q_u32(a + 4), m24)),
                                         vmaxq_u32(vandq_u32(vld1q_u32(b), m24), vandq_u32(vld1q_u32(b + 4), m24)));
                uint32x2_t p = vpmax_u32(vget_low_u32(m), vget_high_u32(m));
                vst1_lane_u32(&s->far_[y][x], vpmax_u32(p, p), 0);
            }
        }
    else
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
    s->any = 1;
    s->cells += (s->dirty_y1 - s->dirty_y0 + 1) * (s->dirty_x1 - s->dirty_x0 + 1);
    s->dirty_y0 = s->dirty_x0 = 99;
    s->dirty_y1 = s->dirty_x1 = 0;
    s->n = 0;
    s->scans++;
}
/* The map out of the edges of the polygons, without reading the depths again: the rows of a polygon that are behind all they touch
   lose their pixels before anything is calculated for them; an opaque polygon, once drawn, brings the cells that it covers whole, in
   both rows, to its farthest depth there. Not if one of its texels was a hole (f3d_hole: a texture of an "opaque" polygon can have
   them). (0x200: a polygon with the "equal" test can put a pixel up to 0xff farther.) */
extern u32 f3d_hole[2] __attribute__((visibility("hidden")));
extern u8 *f3d_rts[2] __attribute__((visibility("hidden")));
static volatile int hid_maps;        /* bins being drawn with the map of what is covered */
struct hrow { u32 base, step, one, fixed, sh; };
static inline void hid_kind(struct hrow *k, u32 flags, const u32 *a8, int lo)
{
    k->sh = 4 - lo;
    k->one = 0;
    if (flags & 8) {
        k->base = 0; k->step = 0xb0; k->fixed = flags & 0x30;
        if (k->fixed)
            k->one = *a8;
    } else {
        k->base = 0x160; k->step = 0x210; k->fixed = flags & 0x10;
        if (k->fixed)
            k->one = (u32)*(const unsigned short *)((const u8 *)a8 + 8) << 9;
    }
}
/* Of the rows with something to see, the part that is surely hidden at the beginning and at the end is not calculated either (in groups of
   8 pixels from the start of the row; the steps along the row stay the ones of the whole row). In Ultimate Spider-Man that is 27% of
   the pixels of those rows, in TrackMania 10%. TEST: DSFAST_CUT=0. */
extern const unsigned short *f3d_cutp[2] __attribute__((visibility("hidden")));
static unsigned short hid_cut[2][64];
static u32 hid_cut_n[2];
static int hid_cuts = 1;
static int hid_early = 1;                    /* TEST: DSFAST_NONE=0 */
static u32 hid_last[2], hid_none_n;      /* rows up to the last one with something to see; 0: the polygon has none */
static struct hid *hid_rows(u8 *rt, u8 *edge, u8 *poly, u32 scan, u32 height, u32 flags, const u32 *a8, const int lo)
{
    u32 q = hid_st[0].rt != rt, r, out = 0, cuts = 0, last = 0;
    struct hid *s = &hid_st[q];
    struct hrow k;
    hid_last[q] = height;
    if (s->rt != rt || !s->map || (*(const u32 *)(poly + 4) & 0x4000) || scan + height > 32u >> lo)
        return 0;
    if (!s->any) {                           /* nothing covers anything yet (Castlevania: never) */
        s->rows += height;
        f3d_rts[q] = rt;
        f3d_cutp[q] = 0;
        f3d_hole[q] = 1;
        return !(flags & 1) && (*(const u32 *)(poly + 4) & 0x1f0000) == 0x1f0000 ? s : 0;
    }
    hid_kind(&k, flags, a8, lo);
    for (r = 0; r < height; r++) {
        const u8 *e = edge + r * 4;
        u32 n = *(const unsigned short *)(e + 1584), x0 = *(const unsigned short *)(e + 1408), w = k.one, c, ce;
        const u32 *f = s->far_[(scan + r) >> 1];
        hid_cut[q][r] = 0;
        hid_cut[q][r + 32] = 0xffff;
        if (!n)
            continue;
        if (!k.fixed) {
            s32 d = *(const s32 *)(e + k.step);
            w = *(const u32 *)(e + k.base) + (d < 0 ? (u32)d : 0);
        }
        if (w <= 0x204) {
            last = r + 1;
            continue;
        }
        w -= 0x204;
        for (c = x0 >> k.sh, ce = (x0 + n - 1) >> k.sh; c <= ce && f[c] < w; c++)
            ;
        if (c > ce) {
            *(unsigned short *)(edge + r * 4 + 1584) = 0;
            out++;
            continue;
        }
        last = r + 1;
        if (n > 8) {
            u32 a = c << k.sh > x0 ? ((c << k.sh) - x0) & ~7u : 0, z;
            while (f[ce] < w)
                ce--;
            z = (((ce + 1) << k.sh) - x0 + 7) & ~7u;
            if (a || z < n) {
                hid_cut[q][r] = a;
                if (z < n)
                    hid_cut[q][r + 32] = z;
                cuts++;
            }
        }
    }
    hid_last[q] = last;
    hid_cut_n[q] += cuts;
    s->rows += height;
    s->rout += out;
    f3d_rts[q] = rt;
    f3d_cutp[q] = cuts && hid_cuts ? hid_cut[q] : 0;
    f3d_hole[q] = 1;                         /* (until the drawing says that there was none) */
    return !(flags & 1) && (*(const u32 *)(poly + 4) & 0x1f0000) == 0x1f0000 ? s : 0;
}
static void hid_cover(struct hid *s, const u8 *edge, u32 scan, u32 height, u32 flags, const u32 *a8, const int lo)
{
    struct hrow k;
    u32 r, mask;
    if (f3d_hole[s - hid_st])
        return;
    hid_kind(&k, flags, a8, lo);
    mask = (1u << k.sh) - 1;
    for (r = scan & 1; r + 1 < height; r += 2) {
        const u8 *e = edge + r * 4;
        u32 n0 = *(const unsigned short *)(e + 1584), n1 = *(const unsigned short *)(e + 1588), a, b, x, y, w = k.one, c, ce, *f;
        if (n0 <= mask || n1 <= mask)
            continue;
        a = *(const unsigned short *)(e + 1408); b = *(const unsigned short *)(e + 1412);
        x = a > b ? a : b;
        y = a + n0 < b + n1 ? a + n0 : b + n1;
        c = (x + mask) >> k.sh;
        ce = y >> k.sh;
        if (c >= ce || x >= y)
            continue;
        if (!k.fixed) {
            s32 d0 = *(const s32 *)(e + k.step), d1 = *(const s32 *)(e + k.step + 4);
            u32 w0 = *(const u32 *)(e + k.base) + (d0 > 0 ? (u32)d0 : 0), w1 = *(const u32 *)(e + k.base + 4) + (d1 > 0 ? (u32)d1 : 0);
            w = w0 > w1 ? w0 : w1;
        }
        w += 2;
        for (f = s->far_[(scan + r) >> 1]; c < ce; c++)
            if (f[c] > w) {
                f[c] = w;
                s->any = 1;
            }
    }
}
typedef void (*rp4_fn)(u8 *, u8 *, u8 *, u32, u32);
static inline __attribute__((always_inline)) void hid_polygon(u8 *rt, u8 *poly, u8 *verts, u32 min_y, u32 max_y, const int lo)
{
    struct hid *s = hid_st[0].rt == rt ? &hid_st[0] : &hid_st[1];
    if (s->rt == rt && !s->off) {
        u32 at = (u32)(poly - s->op0), a, w, x, y, x0, x1, y0, y1;
        struct hbox b;
        if (s->lists && at < 2048 * 20) {
            at /= 20;
            f3d_le_rt[s - hid_st] = s->le[at] ? rt : 0;
            b = s->bx[s->at[at]];
        } else {
            f3d_le_rt[s - hid_st] = 0;
            hid_box(poly, verts, &b);
        }
        if (!hid_k)
            goto out;
        a = *(const u32 *)(poly + 4);
        x0 = b.x0 >> (4 - lo);
        x1 = b.x1 >> (4 - lo);
        if (x0 > 31) x0 = 31;
        if (x1 > 31) x1 = 31;
        y0 = b.y0 < min_y ? 0 : (b.y0 - min_y) >> 1;
        y1 = b.y1 < min_y ? 0 : (b.y1 - min_y) >> 1;
        if (y0 > (15u >> lo)) y0 = 15 >> lo;
        if (y1 > (15u >> lo)) y1 = 15 >> lo;
        s->seen++;
        if (s->n >= (u32)hid_k && s->dirty_y0 <= s->dirty_y1)
            hid_scan(s);
        if (((a >> 4) & 3) != 3) {           /* (shadows also mark what is behind) */
            w = b.w0 > HID_GAP(b.w0) ? b.w0 - HID_GAP(b.w0) : 0;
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
out:
    ((rp4_fn)(void *)(lo ? hid1_tramp : hid_tramp))(rt, poly, verts, min_y, max_y);
}
static void hid_render_polygon_4x(u8 *rt, u8 *poly, u8 *verts, u32 y0, u32 y1) { hid_polygon(rt, poly, verts, y0, y1, 0); }
static void hid_render_polygon_1x(u8 *rt, u8 *poly, u8 *verts, u32 y0, u32 y1) { hid_polygon(rt, poly, verts, y0, y1, 1); }
static void hid_draw(u8 *rt, u32 bin, void (*orig)(u8 *), int lo)
{
    struct hid *s = hid_slot(rt);
    u32 i, t = 0, way = 1;
    if (hid_on == 1) {
        u32 b = __sync_fetch_and_add(&hid_bins, 1);
        if (b < 8 * 12) {
            way = !(b / 12 & 2);
            t = thread_us() | 1;
        } else {
            if (b == 8 * 12) {
                hid_use = hid_us[1] < hid_us[0];
                if (hid_use) hid_yes++; else hid_no++;
            } else if (b == 72 * 12 - 1)
                hid_us[0] = hid_us[1] = hid_bins = 0;
            way = hid_use;
        }
        if (!way) {
            orig(rt);
            if (t)
                __sync_fetch_and_add(&hid_us[0], thread_us() - t);
            return;
        }
        __sync_fetch_and_add(&hid_drawn, 1);
    }
    s->lo = lo;
    s->n = 0;
    s->dirty_y0 = s->dirty_x0 = 99;
    s->dirty_y1 = s->dirty_x1 = 0;
    for (i = 0; i < 512; i += 4)
        vst1q_u32(&s->far_[0][0] + i, vdupq_n_u32(0xffffffffu));
    s->any = 0;
    hid_sort(s, rt, bin);
    s->off = 0;
    s->map = hid_edges;
    __sync_fetch_and_add(&hid_maps, hid_edges);
    orig(rt);
    __sync_fetch_and_sub(&hid_maps, hid_edges);
    s->map = 0;
    s->off = 1;                              /* (outside of here the polygons are drawn as always) */
    f3d_le_rt[s - hid_st] = 0;
    if (t)
        __sync_fetch_and_add(&hid_us[1], thread_us() - t);
}
/* DSFAST_HID=2 (check): the bin is drawn as before, then with this, and the two are compared */
static void hid_check(u8 *rt, u32 bin, void (*orig)(u8 *), int lo)
{
    static u32 keep[2][0x8000];
    struct hid *s = hid_slot(rt);
    u32 *k = keep[s - hid_st], *c = (u32 *)rt, i, bad = 0;
    s->off = 1;
    orig(rt);
    memcpy(k, c, 0x20000);
    hid_draw(rt, bin, orig, lo);
    for (i = 0; i < 0x8000; i++)
        bad += (!lo || !(i & 0x3000)) && c[i] != k[i];
    __sync_fetch_and_add(&hid_chk, 1);
    if (bad) {
        u32 m = __sync_fetch_and_add(&hid_mism, 1), at = 0;
        for (i = 0; i < 0x4000 && at == 0; i++)
            if ((!lo || !(i & 0x3000)) && (c[i] != k[i] || c[i + 0x4000] != k[i + 0x4000]))
                at = i + 1;
        if (m < 8 && at--) {
            hid_ex[m][0] = bin; hid_ex[m][1] = at; hid_ex[m][2] = k[at]; hid_ex[m][3] = c[at];
            hid_ex[m][4] = k[at + 0x4000]; hid_ex[m][5] = c[at + 0x4000];
        }
        __sync_fetch_and_add(&hid_px, bad);
    }
}
/* low resolution: DraStic's loop over the bins of this thread, one at a time */
static void hid_render_bins_1x(u8 *rt)
{
    void (*orig)(u8 *) = (void (*)(u8 *))(void *)hid1_bins;
    u32 base = rt[0x240aa], step = rt[0x240ab], bin;
    if (!step || step > 12) {
        orig(rt);
        return;
    }
    rt[0x240ab] = 12;
    for (bin = base; bin < base + 12 / step * step && bin < 12; bin += step) {
        rt[0x240aa] = (u8)bin;
        if (hid_on == 2)
            hid_check(rt, bin, orig, 1);
        else
            hid_draw(rt, bin, orig, 1);
    }
    rt[0x240aa] = (u8)base;
    rt[0x240ab] = (u8)step;
}
static void hid_setup(void)                  /* after f3d_setup: takes its place in the call */
{
    const char *e = getenv("DSFAST_HID"), *k = getenv("DSFAST_HIDK");
    if ((e && *e == '0') || pf_tramp[0] != 0xe16d42f4u || pf_tramp[1] != 0xe591c008u)
        return;
    if (k)
        for (hid_k = 0; *k >= '0' && *k <= '9'; k++)
            hid_k = hid_k * 10 + *k - '0';
    if (getenv("DSFAST_NONE"))
        hid_early = 0;
    if (getenv("DSFAST_CUT"))
        hid_cuts = 0;
    hid_st[0].off = hid_st[1].off = 1;
    memcpy(hid_tramp, pf_tramp, 16);
    mprotect((void *)((u32)hid_tramp & ~4095u), 8192, 7);
    flush_icache(hid_tramp, hid_tramp + 4);
    pf_tramp[0] = 0xe51ff004u;
    pf_tramp[1] = (u32)hid_render_polygon_4x;
    flush_icache(pf_tramp, pf_tramp + 4);
    if (*(u32 *)0x080718a0u == 0xe16d42f4u && *(u32 *)0x080718a4u == 0xe591c008u &&
        *(u32 *)0x08074338u == 0xe2803909u && *(u32 *)0x0807433cu == 0xe16d42f4u && f3d_lo_on() && !getenv("DSFAST_HIDLO")) {
        ov_hook(hid1_tramp, 0x080718a0u, (void *)hid_render_polygon_1x);
        ov_hook(hid1_bins, 0x08074338u, (void *)hid_render_bins_1x);
    }
    if (getenv("DSFAST_EDGES"))              /* TEST: DSFAST_EDGES=0 the map out of the depths, as before */
        hid_edges = 0, hid_k = k ? hid_k : 24;
    hid_on = e && (*e == '2' || *e == '3') ? *e - '0' : 1;
}
static void hid_write(void *f)
{
    const struct hid *a = &hid_st[0], *b = &hid_st[1];
    if (hid_on)
        log_printf(f, "polygons behind what is drawn: %u of %u left out; put before others %u, stopped by a tie %u; map: %u updates, %u cells; "
                   "rows %u, left out %u, cut %u, polygons left without rows %u; used in %u bins, faster %u times, slower %u; checked %u bins, different %u (%u words)\n", a->skip + b->skip, a->seen + b->seen, a->moved + b->moved,
                   a->held + b->held, a->scans + b->scans, a->cells + b->cells, a->rows + b->rows, a->rout + b->rout, hid_cut_n[0] + hid_cut_n[1], hid_none_n, hid_drawn, hid_yes, hid_no, hid_chk, hid_mism, hid_px);
    for (u32 i = 0; i < 8 && i < hid_mism; i++)
        log_printf(f, "  bin %u, pixel %u: colour %08x now %08x, depth %08x now %08x\n", hid_ex[i][0], hid_ex[i][1], hid_ex[i][2], hid_ex[i][3], hid_ex[i][4], hid_ex[i][5]);
}
