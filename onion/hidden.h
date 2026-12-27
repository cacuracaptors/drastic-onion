/* ------------------------------------------------------------------ 27. what is behind something else is not drawn
   (Regis' idea: in GTA Chinatown Wars viaducts, walls and awnings cover much of the streets.) Per bin (32 lines) of the
   high-resolution 3D: the big opaque polygons that are nearer than everything listed before them on their part of the
   screen go first; then the farthest depth of each tile of 32x8 pixels is read once, and a polygon farther than all the
   tiles it touches is skipped whole (its edges are not even calculated). Same picture: a polygon only passes ahead of
   another when they do not touch on the screen or when it is nearer in all its points, so ties are drawn as before. */
#include <arm_neon.h>
#define FN_RENDER_POLYGON_4X 0x080750b8u
#define HID_K 8
static u32 hid_tramp[4] __attribute__((aligned(16)));
static int hid_on;
struct hid { u8 *rt, *polys, *verts; int n, k, ready; u32 tile[4][16]; };
static struct hid hid_st[2];
static volatile u32 hid_bins, hid_scans, hid_occ, hid_seen, hid_skip, hid_bad, hid_px, hid_chk, hid_mism;
struct hbox { s32 x0, x1, y0, y1; u32 w0, w1; };
#define HID_N 640
static struct hbox hid_bx[2][HID_N];
static int hid_slot(u8 *rt)                  /* each of the two 3D threads has its own render target */
{
    if (hid_st[0].rt == rt || __sync_bool_compare_and_swap(&hid_st[0].rt, (u8 *)0, rt))
        return 0;
    return 1;
}
static void hid_box(const u8 *p, const u8 *verts, struct hbox *b)
{
    u32 i, n = *(const u32 *)(p + 8) & 15;
    const u8 *v = verts + (u32)*(const unsigned short *)(p + 18) * 16;
    b->x0 = b->y0 = 0x7fffffff;
    b->x1 = b->y1 = -1;
    b->w0 = 0xffffffffu;
    b->w1 = 0;
    for (i = 0; i < n; i++, v += 16) {
        u32 w = *(const u32 *)v;
        s32 x = *(const unsigned short *)(v + 4), y = *(const unsigned short *)(v + 6);
        if (x < b->x0) b->x0 = x;
        if (x > b->x1) b->x1 = x;
        if (y < b->y0) b->y0 = y;
        if (y > b->y1) b->y1 = y;
        if (w < b->w0) b->w0 = w;
        if (w > b->w1) b->w1 = w;
    }
}
#define HID_GAP(w) (((w) >> 9) + 0x200)      /* rounding of the depth along edges and rows; the "equal" test's 0x100 */
static int hid_plain(const u8 *p)            /* w-buffer, not a shadow, normal depth test */
{
    u32 a = *(const u32 *)(p + 4);
    return (p[9] & 8) && ((a >> 4) & 3) != 3 && !(a & 0x4000);
}
static struct hid *hid_begin(u8 *rt, u32 bin)
{
    struct hid *s;
    u8 *v = *(u8 **)(rt + 0x24000), *g = *(u8 **)(rt + 0x24004);
    u32 sel = g[0x9a88] ^ 1;
    unsigned short *l = (unsigned short *)(v + 0x283cc0 + bin * 0x1004);
    u32 n = *(u32 *)((u8 *)l + 0x1000), i, j, no = 0;
    s32 top = (s32)bin * 32, bot = top + 32;
    unsigned short occ[HID_K];
    int t = hid_slot(rt);
    struct hbox *bx = hid_bx[t];
    s = &hid_st[t];
    s->rt = rt;
    s->polys = g + sel * 0xa004 + 0x39aa4;
    s->verts = g + sel * 0x18004 + 0x9a9c;
    s->n = s->k = s->ready = 0;
    if (n < 4 || n > HID_N)
        return s;
    /* the biggest near ones */
    for (i = 0; i < n; i++) {
        const u8 *p = s->polys + (u32)l[i] * 20;
        struct hbox b;
        s32 h;
        hid_box(p, s->verts, &bx[i]);
        if (!hid_plain(p))
            continue;
        b = bx[i];
        h = (b.y1 < bot ? b.y1 : bot) - (b.y0 > top ? b.y0 : top);
        if (h < 16 || (b.x1 - b.x0) * h < 2048)
            continue;
        for (j = 0; j < i; j++) {            /* may it pass ahead of all the ones listed before it? */
            const u8 *q = s->polys + (u32)l[j] * 20;
            struct hbox c;
            u32 m;
            for (m = 0; m < no; m++)
                if (occ[m] == l[j])
                    break;
            if (m < no)
                continue;                    /* that one goes first too, in the same order */
            c = bx[j];
            if (c.x1 < b.x0 - 1 || c.x0 > b.x1 + 1 || c.y1 < b.y0 - 1 || c.y0 > b.y1 + 1)
                continue;
            if (((*(const u32 *)(q + 4) >> 4) & 3) != 3 && c.w0 > b.w1 + HID_GAP(b.w1))
                continue;
            break;
        }
        if (j < i)
            continue;
        occ[no] = l[i];
        no++;
        if (no == HID_K)
            break;
    }
    if (!no)
        return s;
    /* occluders first (their own order kept), the others after them (theirs too) */
    {
        unsigned short tmp[HID_N];
        u32 o = 0, m;
        for (i = 0; i < n; i++) {
            for (m = 0; m < no && occ[m] != l[i]; m++)
                ;
            if (m == no)
                tmp[o++] = l[i];
        }
        for (m = 0; m < no; m++)
            l[m] = occ[m];
        for (i = 0; i < o; i++)
            l[no + i] = tmp[i];
    }
    s->k = (int)no;
    __sync_fetch_and_add(&hid_bins, 1);
    __sync_fetch_and_add(&hid_occ, no);
    return s;
}
static void hid_scan(struct hid *s)
{
    const u32 *d = (const u32 *)(s->rt + 0x10000);
    uint32x4_t m24 = vdupq_n_u32(0xffffff);
    int r, y, x, k;
    for (r = 0; r < 4; r++) {
        uint32x4_t m[16];
        for (x = 0; x < 16; x++)
            m[x] = vdupq_n_u32(0);
        for (y = 0; y < 8; y++)
            for (x = 0; x < 16; x++, d += 32) {
                uint32x4_t a = m[x];
                for (k = 0; k < 32; k += 8)
                    a = vmaxq_u32(a, vmaxq_u32(vandq_u32(vld1q_u32(d + k), m24), vandq_u32(vld1q_u32(d + k + 4), m24)));
                m[x] = a;
            }
        for (x = 0; x < 16; x++) {
            uint32x2_t p = vpmax_u32(vget_low_u32(m[x]), vget_high_u32(m[x]));
            s->tile[r][x] = vget_lane_u32(vpmax_u32(p, p), 0);
        }
    }
    s->ready = 1;
    __sync_fetch_and_add(&hid_scans, 1);
}
typedef void (*rp4_fn)(u8 *, u8 *, u8 *, u32, u32);
static void hid_render_polygon_4x(u8 *rt, u8 *poly, u8 *verts, u32 min_y, u32 max_y)
{
    struct hid *s = hid_st[0].rt == rt ? &hid_st[0] : &hid_st[1];
    if (s->rt == rt && s->k) {
        if (s->n == 0 && (poly < s->polys || poly >= s->polys + 2048 * 20 || verts != s->verts)) {
            hid_bad++;                       /* not the lists expected: leave everything as it is */
            s->k = 0;
        } else if (s->n++ >= s->k) {
            struct hbox b;
            s32 y0, y1, x0, x1, x, y;
            u32 a = *(u32 *)(poly + 4), w;
            if (!s->ready)
                hid_scan(s);
            hid_seen++;
            if ((poly[9] & 8) && ((a >> 4) & 3) != 3) {
                hid_box(poly, verts, &b);
                w = b.w0 > HID_GAP(b.w0) ? b.w0 - HID_GAP(b.w0) : 0;
                x0 = b.x0 >> 5;
                if (x0 > 15) x0 = 15;
                x1 = b.x1 >> 5;
                if (x1 > 15) x1 = 15;
                y0 = b.y0 - (s32)min_y;
                y1 = b.y1 - (s32)min_y;
                y0 = y0 < 0 ? 0 : y0 >> 3;
                y1 = y1 > 31 ? 3 : y1 >> 3;
                for (y = y0; y <= y1; y++)
                    for (x = x0; x <= x1; x++)
                        if (s->tile[y][x] > w)
                            goto draw;
                hid_skip++;
                return;
            }
        }
    }
draw:
    ((rp4_fn)(void *)hid_tramp)(rt, poly, verts, min_y, max_y);
}
/* DSFAST_HID=2 (check): the bin is drawn as before, then with this, and the two are compared */
static u32 hid_cc[2][32 * 512], hid_cd[2][32 * 512];
static void hid_check(u8 *rt, u32 bin, void (*orig)(u8 *))
{
    int t = hid_slot(rt), i;
    u32 *c = (u32 *)rt, *d = (u32 *)(rt + 0x10000), bad = 0;
    hid_st[t].rt = rt;
    hid_st[t].k = 0;
    orig(rt);
    memcpy(hid_cc[t], c, sizeof hid_cc[t]);
    memcpy(hid_cd[t], d, sizeof hid_cd[t]);
    hid_begin(rt, bin);
    orig(rt);
    for (i = 0; i < 32 * 512; i++)
        bad += c[i] != hid_cc[t][i] || d[i] != hid_cd[t][i];
    __sync_fetch_and_add(&hid_chk, 1);
    if (bad) {
        __sync_fetch_and_add(&hid_mism, 1);
        __sync_fetch_and_add(&hid_px, bad);
    }
}
static void hid_setup(void)
{
    const char *e = getenv("DSFAST_HID");    /* TEST: 0 off, 2 check */
    if ((e && *e == '0') || *(u32 *)FN_RENDER_POLYGON_4X != 0xe16d42f4u || *(u32 *)(FN_RENDER_POLYGON_4X + 4) != 0xe591c008u)
        return;
    hid_tramp[0] = *(u32 *)FN_RENDER_POLYGON_4X;         /* strd r4, [sp, #-36]! */
    hid_tramp[1] = *(u32 *)(FN_RENDER_POLYGON_4X + 4);   /* ldr ip, [r1, #8] */
    hid_tramp[2] = 0xe51ff004u;
    hid_tramp[3] = FN_RENDER_POLYGON_4X + 8;
    mprotect((void *)((u32)hid_tramp & ~4095u), 8192, 7);
    flush_icache(hid_tramp, hid_tramp + 4);
    patch(FN_RENDER_POLYGON_4X, (void *)hid_render_polygon_4x);
    hid_on = e && *e == '2' ? 2 : 1;
}
static void hid_write(void *f)
{
    if (hid_on)
        log_printf(f, "hidden: bins with big near polygons %u (%u of them), scans %u, polygons after them %u, skipped %u; other lists %u; "
                   "checked %u bins, different %u (%u pixels)\n", hid_bins, hid_occ, hid_scans, hid_seen, hid_skip, hid_bad,
                   hid_chk, hid_mism, hid_px);
}
