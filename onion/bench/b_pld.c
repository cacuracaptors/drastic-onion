/* bench3: v5, v8 and v9 (cheap perspective) on calls recorded in-game (DSFAST_FAST3D=8 -> f3d_dump.bin); each one is compared with
   DraStic's own rows and timed (best of R, the variants alternating). Usage: bench3 dump.bin [maxcalls] [reps] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <arm_neon.h>
typedef unsigned char u8; typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned long long u64;
typedef unsigned short u16;
static int f3d_skip;
static inline u8 *f3d_v3dx(u8 *rt) { return *(u8 **)(rt + 0x24000) + 0x34d000; }
#include "../f3d_v5.h"
#define F3D_NAME f3d_draw_v8
#include "../f3d_v8.h"
#undef F3D_NAME
#define F3D_NAME f3d_draw_v9
#define F3D_PERSP 5
#include "../f3d_v8.h"
#undef F3D_NAME
#undef F3D_PLD
#define F3D_NAME f3d_draw_p1
#define F3D_PLD 1
#include "../f3d_v8.h"
#undef F3D_NAME
#undef F3D_PLD
#define F3D_NAME f3d_draw_p9
#define F3D_PLD 9
#include "../f3d_v8.h"
#undef F3D_NAME
#undef F3D_PLD
#define F3D_NAME f3d_draw_p4
#define F3D_PLD 4
#include "../f3d_v8.h"
#undef F3D_NAME
#undef F3D_PLD
#define F3D_NAME f3d_draw_p2
#define F3D_PLD 2
#include "../f3d_v8.h"
#undef F3D_NAME
#undef F3D_PLD
#define F3D_NAME f3d_draw_p5
#define F3D_PLD 5
#include "../f3d_v8.h"
#undef F3D_NAME
#undef F3D_PLD
#define F3D_NAME f3d_draw_p11
#define F3D_PLD 11
#include "../f3d_v8.h"
#undef F3D_NAME
typedef int (*draw_fn)(u8 *, u8 *, u8 *, u32, u32 *, u32 *, int, int, u8 *);
static u32 cd, dd; static double mz;
static s64 now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (s64)t.tv_sec * 1000000000LL + t.tv_nsec; }
struct rec { u32 hd[16]; u8 *edge, *tex, *pal, *cb, *db, *ca, *da; u8 poly[32]; u8 tc[64]; };
#define NV 9
#define N16(p, o) (*(u16 *)((p) + (o)))
int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "f3d_dump.bin", "rb");
    u32 maxc = argc > 2 ? atoi(argv[2]) : 800, reps = argc > 3 ? atoi(argv[3]) : 7, n = 0, i, v, rep, k;
    struct rec *R = malloc(sizeof(struct rec) * maxc);
    u8 *rt = calloc(1, 0x30000), *vb = calloc(1, 0x34e000), *c = malloc(33 << 11), *d = malloc(33 << 11), *ids = calloc(1, 33 << 9);
    draw_fn fn[NV] = { f3d_draw_v5, f3d_draw_v8, f3d_draw_v9, f3d_draw_p1, f3d_draw_p9, f3d_draw_p4, f3d_draw_p2, f3d_draw_p5, f3d_draw_p11 };
    const char *nm[NV] = { "v5", "v8", "v9", "pld1", "pld9", "pld4", "pld2", "pld5", "pld11" };
    s64 best[NV][2]; u32 bad[NV] = { 0 }; u64 px[2] = { 0 }; u32 calls[2] = { 0 };
    static u8 *tx[64]; static u32 tsz[64], tn;
    if (!f) { perror("dump"); return 1; }
    *(u8 **)(rt + 0x24000) = vb;
    while (n < maxc) {
        struct rec *r = &R[n]; u32 rb, tb, pb, tail, q, f5;
        if (fread(r->hd, 4, 16, f) != 16 || r->hd[0] != 0x33443346) break;
        rb = r->hd[2] << 11; tb = r->hd[11]; pb = r->hd[12]; f5 = r->hd[1] & 31;
        r->edge = malloc(2048); r->tex = malloc(tb + 64); r->pal = pb ? malloc(pb) : 0;
        r->cb = malloc(rb); r->db = malloc(rb); r->ca = malloc(rb); r->da = malloc(rb);
        if (!r->da) { printf("memoria\n"); break; }
        fread(r->edge, 1, 2048, f); fread(r->tex, 1, tb, f); if (pb) fread(r->pal, 1, pb, f);
        fread(r->cb, 1, rb, f); fread(r->db, 1, rb, f); fread(r->ca, 1, rb, f); fread(r->da, 1, rb, f); fread(&tail, 4, 1, f);
        for (q = 0; q < 64; q++) if (tx[q] && tsz[q] == tb && !memcmp(tx[q], r->tex, tb)) { free(r->tex); r->tex = tx[q]; break; }
        if (q == 64) { tx[tn & 63] = r->tex; tsz[tn & 63] = tb; tn++; }
        if (f5 != 0x0e && f5 != 0x0a) { free(r->edge); free(r->cb); free(r->db); free(r->ca); free(r->da); free(r->pal); continue; }   /* (no id plane in the dump) */
        memset(r->poly, 0, 32); memset(r->tc, 0, 64);
        N16(r->poly, 2) = (u16)r->hd[5]; *(u32 *)(r->poly + 4) = r->hd[4]; *(u8 **)(r->poly + 0xc) = r->tc;
        *(u8 **)(r->tc + 0xc) = r->tex; *(u8 **)(r->tc + 0x10) = r->pal; N16(r->tc, 0x24) = r->hd[6]; N16(r->tc, 0x26) = r->hd[7]; r->tc[0x2e] = r->hd[8];
        calls[f5 == 0x0a]++;
        for (k = 0; k < r->hd[2]; k++) px[f5 == 0x0a] += N16(r->edge, 1584 + k * 4);
        n++;
    }
    f3d_v8_init();
    printf("%u calls: 0e %u (%llu px), 0a %u (%llu px)\n", n, calls[0], px[0], calls[1], px[1]);
    for (v = 0; v < NV; v++) best[v][0] = best[v][1] = 1LL << 62;
    for (rep = 0; rep < reps; rep++)
        for (v = 0; v < NV; v++) {
            s64 tot[2] = { 0 }, t0;
            for (i = 0; i < n; i++) {
                struct rec *r = &R[i]; u32 rb = r->hd[2] << 11, g = (r->hd[1] & 31) == 0x0a;
                *(u32 *)(vb + 0x34d040) = r->hd[9]; *(u32 *)(vb + 0x34d044) = r->hd[10];
                memcpy(c, r->cb, rb); memcpy(d, r->db, rb);
                t0 = now_ns();
                fn[v](rt, r->edge, r->poly, r->hd[2], (u32 *)c, (u32 *)d, g, 0, ids);
                tot[g] += now_ns() - t0;
                if (!rep && (memcmp(c, r->ca, rb) || memcmp(d, r->da, rb))) { u32 q; bad[v]++; for (q = 0; q < rb / 4; q++) { s32 e = (s32)(((u32 *)d)[q] & 0xffffff) - (s32)(((u32 *)r->da)[q] & 0xffffff); if (e < 0) e = -e; if (((u32 *)c)[q] != ((u32 *)r->ca)[q]) cd++; if (e) { dd++; if ((double)e / (((u32 *)r->da)[q] & 0xffffff) > mz) mz = (double)e / (((u32 *)r->da)[q] & 0xffffff); } } }
            }
            for (k = 0; k < 2; k++) if (tot[k] < best[v][k]) best[v][k] = tot[k];
        }
    printf("v9 (both): colour changes in %u pixels, depth in %u, largest depth change %.2g of the depth\n", cd, dd, mz);
    for (v = 0; v < NV; v++)
        printf("%-8s 0e %6.2f ms %5.1f ns/px | 0a %6.2f ms %5.1f ns/px | total %6.2f ms (%+.1f%%) | calls different from DraStic %u\n", nm[v],
               best[v][0] / 1e6, px[0] ? (double)best[v][0] / px[0] : 0, best[v][1] / 1e6, px[1] ? (double)best[v][1] / px[1] : 0,
               (best[v][0] + best[v][1]) / 1e6, 100.0 * (best[v][0] + best[v][1]) / (double)(best[0][0] + best[0][1]) - 100, bad[v]);
    {   /* how much there is to gain: groups of 8, and rows with (almost) no perspective */
        u32 full = 0, none = 0, part = 0, rows = 0, r0 = 0, r4 = 0, r1 = 0; u64 p = 0, p0 = 0, p4 = 0, p1 = 0;
        for (i = 0; i < n; i++) for (k = 0; k < R[i].hd[2]; k++) {
            u8 *e = R[i].edge; u32 np = N16(e, 1584 + k * 4), x0 = N16(e, 1408 + k * 4), a, b;
            double w0 = *(s32 *)(e + k * 4), dw = *(s32 *)(e + 0xb0 + k * 4), w1 = w0 + dw, er;
            u32 *A = (u32 *)R[i].da + k * 512 + x0, *B = (u32 *)R[i].db + k * 512 + x0, *C = (u32 *)R[i].ca + k * 512 + x0, *D = (u32 *)R[i].cb + k * 512 + x0;
            if (!np) continue;
            rows++; p += np;
            if (dw < 0) dw = -dw;
            er = np * dw / (4 * (w0 < w1 ? w0 : w1) + 1);   /* pixels off the straight line, at most */
            if (dw == 0) { r0++; p0 += np; }
            if (er <= 0.25) { r4++; p4 += np; }
            if (er <= 1) { r1++; p1 += np; }
            for (a = 0; a < np; a += 8) {
                u32 h = 0; for (b = a; b < a + 8 && b < np; b++) h += A[b] != B[b] || C[b] != D[b];
                if (h == 8) full++; else if (!h) none++; else part++;
            }
        }
        printf("groups of 8: all drawn %u, none %u, some %u\n", full, none, part);
        printf("rows %u (%llu px): no perspective %u (%llu px), under 1/4 pixel off a straight line %u (%llu px), under 1 pixel %u (%llu px)\n",
               rows, p, r0, p0, r4, p4, r1, p1);
    }
    return 0;
}
