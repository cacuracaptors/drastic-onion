/* The drawing of the 3D polygons (f3d_v8.h) in a file of its own, so that it can be compiled with GCC -O3 (the Miyoo Mini
   toolchain's GCC 8.3: faster code than clang's here, measured on polygons recorded in GTA Chinatown Wars) while the rest of
   libdsfast stays with clang. Any of the two compilers can build it. */
#ifndef F3D_AHEAD
#define F3D_AHEAD 2          /* each row begins in another line of the cache: the beginning of the one this many below is asked for (f3d_v8.h) */
#endif
#ifndef F3D_TAHEAD
#define F3D_TAHEAD 2         /* the same in the small polygons (f3d_tiny.h) */
#endif
#ifndef F3D_LPLD
#define F3D_LPLD 32          /* upright polygons (f3d_level.h): the depth is asked for this many pixels ahead */
#endif
#ifndef F3D_DPLD
#define F3D_DPLD 32          /* the usual polygons: the same */
#endif
#define F3D_OPLD             /* opaque ones: the colour that is there, asked for while the texture is looked up */
#include <arm_neon.h>
typedef unsigned char u8;
typedef unsigned int u32;
typedef int s32;
typedef long long s64;
typedef unsigned long long u64;
#define HIDDEN __attribute__((visibility("hidden")))
HIDDEN u8 *f3d_le_rt[2];
HIDDEN u8 *f3d_rts[2];
HIDDEN u32 f3d_hole[2];     /* 0: the polygon just drawn had no hole in its texture (hidden.h) */
HIDDEN const unsigned short *f3d_cutp[2];     /* hidden.h, by 3D thread; 0: whole rows */
static inline const unsigned short *f3d_cut(u8 *rt) { return rt == f3d_rts[0] ? f3d_cutp[0] : rt == f3d_rts[1] ? f3d_cutp[1] : 0; }
static inline u8 *f3d_v3dx(u8 *rt) { return *(u8 **)(rt + 0x24000) + 0x34d000; }   /* video_3d + 0x100000 + 0x24c000 + 0x1000 */
#define F3D_W 512                 /* pixels from a row to the next */
#define F3D_NAME f3d_draw_v8
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_draw_v9
#define F3D_PERSP 5
#include "f3d_v8.h"
/* only the opaque polygons with the light at its full: a function of its own, as the others would pay for the question */
#define F3D_WHITE
#undef F3D_NAME
#define F3D_NAME f3d_white_v9
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#define F3D_W 256
#define F3D_NAME f3d_white_lo
#include "f3d_v8.h"
#undef F3D_WHITE
#undef F3D_W
#define F3D_W 512
/* the same two with toon, highlight, no texture and one depth for the whole polygon (Spirit Tracks: a third of its
   pixels): functions of their own, so that the usual polygons do not pay for the questions */
#define F3D_EXT
#undef F3D_NAME
#undef F3D_PERSP
#define F3D_NAME f3d_ext_v8
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_ext_v9
#define F3D_PERSP 5
#include "f3d_v8.h"
/* low resolution: DraStic's two drawings (render_polygon_flush_1x, _4x) are the same but for the length of the rows */
#undef F3D_W
#define F3D_W 256
#undef F3D_NAME
#define F3D_NAME f3d_ext_lo
#include "f3d_v8.h"
#undef F3D_EXT
#undef F3D_NAME
#define F3D_NAME f3d_draw_lo
#include "f3d_v8.h"
/* TEST: the exact ones (no F3D_PERSP), only to check the low-resolution drawing bit by bit */
#undef F3D_PERSP
#undef F3D_NAME
#define F3D_NAME f3d_draw_lo8
#include "f3d_v8.h"
#define F3D_EXT
#undef F3D_NAME
#define F3D_NAME f3d_ext_lo8
#include "f3d_v8.h"
#undef F3D_EXT
/* the games that use Z for the depth: the same four (usual / extra kinds, high / low resolution), and the exact ones */
#define F3D_Z
#undef F3D_NAME
#undef F3D_W
#define F3D_W 512
#define F3D_NAME f3d_z8
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_z8_lo
#undef F3D_W
#define F3D_W 256
#include "f3d_v8.h"
#define F3D_EXT
#undef F3D_NAME
#define F3D_NAME f3d_zx8_lo
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_zx8
#undef F3D_W
#define F3D_W 512
#include "f3d_v8.h"
#define F3D_PERSP 5
#undef F3D_NAME
#define F3D_NAME f3d_zx
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_zx_lo
#undef F3D_W
#define F3D_W 256
#include "f3d_v8.h"
#undef F3D_EXT
#undef F3D_NAME
#define F3D_NAME f3d_z_lo
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_z
#undef F3D_W
#define F3D_W 512
#include "f3d_v8.h"
#undef F3D_Z
#define F3D_STEPS 0x0aee0520      /* DraStic's table of 65536 / n */
#include "f3d_level.h"
/* with a look at the holes of the texture, only where polygons are hidden behind others (hidden.h). At the end: the usual ones
   stay together */
#undef F3D_Z
#undef F3D_EXT
#undef F3D_PERSP
#define F3D_PERSP 5
#undef F3D_W
#define F3D_W 512
#define F3D_HOLES
#undef F3D_NAME
#define F3D_NAME f3d_draw_h
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#define F3D_W 256
#define F3D_NAME f3d_draw_hlo
#include "f3d_v8.h"
#define F3D_WHITE
#undef F3D_NAME
#define F3D_NAME f3d_white_hlo
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#define F3D_W 512
#define F3D_NAME f3d_white_h
#include "f3d_v8.h"
#undef F3D_WHITE
#define F3D_EXT
#undef F3D_NAME
#define F3D_NAME f3d_ext_h
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#define F3D_W 256
#define F3D_NAME f3d_ext_hlo
#include "f3d_v8.h"
#undef F3D_EXT
#undef F3D_HOLES
/* opaque, textured, with a light that is not at its full (98% of the pixels of GTA): one colour, several colours; in functions of
   their own, so that the options are not asked for again in every group of 8 pixels. At the end: the usual ones stay together */
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 0
#define F3D_W 512
#define F3D_NAME f3d_lit000
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 0
#define F3D_W 256
#define F3D_NAME f3d_lit001
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 0
#define F3D_W 512
#define F3D_HOLES
#define F3D_NAME f3d_lit010
#include "f3d_v8.h"
#undef F3D_HOLES
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 0
#define F3D_W 256
#define F3D_HOLES
#define F3D_NAME f3d_lit011
#include "f3d_v8.h"
#undef F3D_HOLES
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 1
#define F3D_W 512
#define F3D_NAME f3d_lit100
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 1
#define F3D_W 256
#define F3D_NAME f3d_lit101
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 1
#define F3D_W 512
#define F3D_HOLES
#define F3D_NAME f3d_lit110
#include "f3d_v8.h"
#undef F3D_HOLES
#undef F3D_NAME
#undef F3D_W
#undef F3D_LIT
#define F3D_LIT 1
#define F3D_W 256
#define F3D_HOLES
#define F3D_NAME f3d_lit111
#include "f3d_v8.h"
#undef F3D_HOLES
#undef F3D_LIT
/* shadows: many and tiny (TrackMania: 450 in a picture, 7 us each), so what the usual function gets ready for each polygon is most of it */
#undef F3D_HOLES
#undef F3D_Z
#undef F3D_W
#undef F3D_NAME
#undef F3D_PERSP
#define F3D_PERSP 5
#define F3D_EXT
#define F3D_SHADOW 0
#define F3D_W 512
#define F3D_NAME f3d_shadow00
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_SHADOW
#define F3D_SHADOW 1
#define F3D_W 512
#define F3D_NAME f3d_shadow10
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_SHADOW
#define F3D_SHADOW 0
#define F3D_W 256
#define F3D_NAME f3d_shadow01
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_SHADOW
#define F3D_SHADOW 1
#define F3D_W 256
#define F3D_NAME f3d_shadow11
#include "f3d_v8.h"
#undef F3D_NAME
#undef F3D_W
#undef F3D_SHADOW
#undef F3D_EXT
/* the opaque ones with a texture, by hand (f3d_rows.S); the functions above are for the few that these do not take */
#define F3D_W 512
#define F3D_NAME f3d_fast0
#include "f3d_fast.h"
#undef F3D_NAME
#define F3D_HOLES
#define F3D_NAME f3d_fast0h
#include "f3d_fast.h"
#undef F3D_NAME
#undef F3D_W
#define F3D_W 256
#define F3D_NAME f3d_fast1h
#include "f3d_fast.h"
#undef F3D_NAME
#undef F3D_HOLES
#define F3D_NAME f3d_fast1
#include "f3d_fast.h"
#undef F3D_NAME
#undef F3D_W
HIDDEN int f3d_fast(u8 *rt, u8 *edge, u8 *poly, u32 height, u32 *color, u32 *depth, int kind, int holes, int lo, int alpha, u8 *ids, const u32 *flat, int wconst, int zmode)
{
    typedef int (*fn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, const u32 *, int, int);
    static const fn f[2][2] = { { f3d_fast0, f3d_fast0h }, { f3d_fast1, f3d_fast1h } };
    return f[lo][holes](rt, edge, poly, height, color, depth, kind, alpha, ids, flat, wconst, zmode);
}
typedef int (*f3d_zfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, const u32 *, int);
typedef int (*f3d_zxfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, int, const u32 *, const u32 *, int);
HIDDEN f3d_zfn f3d_zpick(int v, int lo) { return v == 8 ? lo ? f3d_z8_lo : f3d_z8 : lo ? f3d_z_lo : f3d_z; }
HIDDEN f3d_zxfn f3d_zxpick(int v, int lo) { return v == 8 ? lo ? f3d_zx8_lo : f3d_zx8 : lo ? f3d_zx_lo : f3d_zx; }
typedef int (*f3d_xfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, int, const u32 *);
HIDDEN f3d_xfn f3d_shpick(u8 *poly, int lo)
{
    static const f3d_xfn f[2][2] = { { f3d_shadow00, f3d_shadow10 }, { f3d_shadow01, f3d_shadow11 } };
    return f[lo][(*(u32 *)(poly + 4) & 0x3f000000) != 0];
}
HIDDEN f3d_xfn f3d_xhpick(int lo) { return lo ? f3d_ext_hlo : f3d_ext_h; }
HIDDEN f3d_xfn f3d_xpick_lo(int v) { return v == 8 ? f3d_ext_lo8 : f3d_ext_lo; }
HIDDEN f3d_xfn f3d_xpick(int v)
{
    return v == 8 ? f3d_ext_v8 : f3d_ext_v9;
}
typedef int (*f3d_fn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *);
HIDDEN f3d_fn f3d_hpick(int white, int lo) { return white ? lo ? f3d_white_hlo : f3d_white_h : lo ? f3d_draw_hlo : f3d_draw_h; }
HIDDEN f3d_fn f3d_litpick(int several, int holes, int lo)
{
    static const f3d_fn t[8] = { f3d_lit000, f3d_lit001, f3d_lit010, f3d_lit011, f3d_lit100, f3d_lit101, f3d_lit110, f3d_lit111 };
    return t[several * 4 + holes * 2 + lo];
}
HIDDEN f3d_fn f3d_wpick(int v, int lo) { return v == 8 ? 0 : lo ? f3d_white_lo : f3d_white_v9; }
HIDDEN f3d_fn f3d_pick_lo(int v) { return v == 8 ? f3d_draw_lo8 : f3d_draw_lo; }
HIDDEN f3d_fn f3d_pick(int v)
{
    f3d_v8_init();
    return v == 8 ? f3d_draw_v8 : f3d_draw_v9;
}
#include "f3d_tiny.h"
#include "f3d_edges.h"
#include "line2x_draw.h"
#include "fog.h"
