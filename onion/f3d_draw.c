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
HIDDEN u8 *f3d_le_rt[2];
HIDDEN volatile u32 f3d_cnt[4];   /* TEST: filled only with -DF3D_PXCOUNT, read by waits.h */
static inline u8 *f3d_v3dx(u8 *rt) { return *(u8 **)(rt + 0x24000) + 0x34d000; }   /* video_3d + 0x100000 + 0x24c000 + 0x1000 */
#include "f3d_v5.h"
#define F3D_W 512                 /* pixels from a row to the next */
#define F3D_NAME f3d_draw_v8
#include "f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_draw_v9
#define F3D_PERSP 5
#include "f3d_v8.h"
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
typedef int (*f3d_zfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, const u32 *, int);
typedef int (*f3d_zxfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, int, const u32 *, const u32 *, int);
HIDDEN f3d_zfn f3d_zpick(int v, int lo) { return v == 8 ? lo ? f3d_z8_lo : f3d_z8 : lo ? f3d_z_lo : f3d_z; }
HIDDEN f3d_zxfn f3d_zxpick(int v, int lo) { return v == 8 ? lo ? f3d_zx8_lo : f3d_zx8 : lo ? f3d_zx_lo : f3d_zx; }
typedef int (*f3d_xfn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *, int, const u32 *);
HIDDEN f3d_xfn f3d_xpick_lo(int v) { return v == 8 ? f3d_ext_lo8 : f3d_ext_lo; }
HIDDEN f3d_xfn f3d_xpick(int v)
{
    return v == 5 ? 0 : v == 8 ? f3d_ext_v8 : f3d_ext_v9;
}
typedef int (*f3d_fn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *);
HIDDEN f3d_fn f3d_pick_lo(int v) { return v == 8 ? f3d_draw_lo8 : f3d_draw_lo; }
HIDDEN f3d_fn f3d_pick(int v)
{
    f3d_v8_init();
    return v == 5 ? f3d_draw_v5 : v == 8 ? f3d_draw_v8 : f3d_draw_v9;
}
#include "line2x_draw.h"
