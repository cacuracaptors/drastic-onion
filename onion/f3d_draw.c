/* High-resolution 3D: the polygon drawing (f3d_v5.h, f3d_v8.h) in a file of its own, so that it can be compiled with
   GCC 14 -O3 (measured on the Mini Plus on 600 polygons recorded in GTA Chinatown Wars: 5% faster than clang 18 -O2)
   while the rest of libdsfast stays with clang. Any of the two compilers can build it. */
#include <arm_neon.h>
typedef unsigned char u8;
typedef unsigned int u32;
typedef int s32;
typedef long long s64;
typedef unsigned long long u64;
#define HIDDEN __attribute__((visibility("hidden")))
HIDDEN int f3d_skip;
HIDDEN volatile u32 f3d_cnt[4];   /* TEST: filled only with -DF3D_PXCOUNT, read by waits.h */
static inline u8 *f3d_v3dx(u8 *rt) { return *(u8 **)(rt + 0x24000) + 0x34d000; }   /* video_3d + 0x100000 + 0x24c000 + 0x1000 */
/* Where each row of a texture has something to see (first and last texel with alpha), noted when DraStic makes the
   texture (dsfast.c, section 25): flares, smoke, leaves... are mostly transparent, and those pixels went through the
   depth test, the coordinates and the texture before being thrown away. Table by address of DraStic's texture. */
typedef struct { const u8 *tc; u8 first[256], last[256]; } f3d_span;
#define SPANS 1024
HIDDEN f3d_span f3d_spans[SPANS];
HIDDEN int f3d_span_on;
static inline const f3d_span *f3d_span_of(const u8 *tc, u32 tw, u32 th)
{
    const f3d_span *s = &f3d_spans[((u32)tc >> 3) * 2654435761u >> 22];
    return f3d_span_on && s->tc == tc && tw <= 256 && th <= 256 ? s : 0;
}
/* the pixels of the row that can show something: returns how many, *off = the first one (a multiple of 8) */
static u32 f3d_crop(const f3d_span *s, const u8 *e, u32 n, s32 w0, s32 dw, u32 tw, u32 th, u32 sm, u32 tm, u32 *off)
{
    s32 u0 = *(const short *)(e + 704), v0 = *(const short *)(e + 706), du = *(const short *)(e + 880), dv = *(const short *)(e + 882);
    s32 ua = u0 >> 4, ub = (u0 + du) >> 4, va = v0 >> 4, vb = (v0 + dv) >> 4, i, fs = 256, ls = -1, k1, k2;
    float t1, t2, q, wf = (float)w0, df = (float)dw, nw = (float)(s32)n * (float)(s32)(w0 + dw);
    s32 W = (s32)tw, H = (s32)th, lo, hi, j, j0, j1;
    if (ub < ua) { i = ua; ua = ub; ub = i; }
    if (vb < va) { i = va; va = vb; vb = i; }
    va--;
    vb++;
    if (vb - va > 32 || !du)
        return n;
    for (i = va; i <= vb; i++) {                 /* the rows of the texture that this one goes through */
        s32 y = tm ? ((tm == 2 && (i & H)) ? ~i : i) & (H - 1) : i < 0 ? 0 : i >= H ? H - 1 : i;
        if (s->first[y] > s->last[y])
            continue;
        if (s->first[y] < fs) fs = s->first[y];
        if (s->last[y] > ls) ls = s->last[y];
    }
    if (ls < 0)
        return 0;
    if (!fs && ls == W - 1)
        return n;
    if (sm) {                                    /* the texture repeats, or repeats mirrored */
        s32 sh = 31 - __builtin_clz(tw);
        j0 = (ua - 1) >> sh;
        j1 = (ub + 1) >> sh;
        if (j1 - j0 > 3)
            return n;
        lo = 0x7fffffff;
        hi = -0x7fffffff;
        for (j = j0; j <= j1; j++) {
            s32 m = sm == 2 && (j & 1), x0 = j * W + (m ? W - 1 - ls : fs), x1 = j * W + (m ? W - 1 - fs : ls);
            if (x1 < ua - 1 || x0 > ub + 1)      /* not in this row */
                continue;
            if (x0 < lo) lo = x0;
            if (x1 > hi) hi = x1;
        }
        if (hi < lo)
            return 0;
    } else {                                     /* outside, its first or last column */
        lo = fs ? fs : -0x4000;
        hi = ls < W - 1 ? ls : 0x4000;
        if (ub < lo - 1 || ua > hi + 1)
            return 0;
    }
    q = 1.0f / (float)du;
    t1 = (float)(lo * 16 - 2 - u0) * q;
    t2 = (float)((hi + 1) * 16 + 2 - u0) * q;
    if (t2 < t1) { q = t1; t1 = t2; t2 = q; }
    if (t1 <= 0.0f && t2 >= 1.0f)
        return n;
    if (t1 < 0.0f) t1 = 0.0f;
    if (t2 > 1.0f) t2 = 1.0f;
    if (t2 < t1)
        return 0;
    k1 = (s32)(t1 * nw / (wf + t1 * df)) - 2;
    k2 = (s32)(t2 * nw / (wf + t2 * df)) + 3;
    if (k1 < 0) k1 = 0;
    if (k2 > (s32)n) k2 = (s32)n;
    k1 &= ~7;
    if (k2 <= k1)
        return 0;
    *off = (u32)k1;
    return (u32)(k2 - k1);
}
#include "f3d_v5.h"
#define F3D_NAME f3d_draw_v8
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_draw_v9
#define F3D_PERSP 5
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_draw_half
#define F3D_HALFT 17
#include "f3d_v8.h"
/* the same three with toon, highlight, no texture and one depth for the whole polygon (Spirit Tracks: a third of its
   pixels): functions of their own, so that the usual polygons do not pay for the questions */
#define F3D_EXT
#undef F3D_NAME
#undef F3D_PERSP
#undef F3D_HALFT
#define F3D_NAME f3d_ext_v8
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_ext_v9
#define F3D_PERSP 5
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_ext_half
#define F3D_HALFT 17
#include "f3d_v8.h"
typedef int (*f3d_xfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, int, const u32 *);
HIDDEN f3d_xfn f3d_xpick(int v)
{
    return v == 5 ? 0 : v == 8 ? f3d_ext_v8 : v == 10 ? f3d_ext_half : f3d_ext_v9;
}
typedef int (*f3d_fn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *);
HIDDEN f3d_fn f3d_pick(int v)
{
    f3d_v8_init();
    return v == 5 ? f3d_draw_v5 : v == 8 ? f3d_draw_v8 : v == 10 ? f3d_draw_half : f3d_draw_v9;
}
#include "line2x_draw.h"
