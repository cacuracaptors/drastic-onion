/* rows: how long the rows of the recorded polygons are, and what a row and a pixel cost (least squares per call) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../f3d_draw.c"
typedef unsigned short u16;
struct rec { u32 hd[16]; u8 *edge, *tex, *pal, *cb, *db; u8 poly[32], tc[64]; };
#define N16(p, o) (*(u16 *)((u8 *)(p) + (o)))
static s64 now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
int main(int ac, char **av)
{
    FILE *f = fopen(av[1], "rb"); u32 maxc = atoi(av[2]), n = 0, i, k, rep, v; struct rec *R = calloc(maxc, sizeof *R);
    static u8 vb[0x350000], rt[0x24100] __attribute__((aligned(64))), c[1 << 17] __attribute__((aligned(64))), d[1 << 17] __attribute__((aligned(64))), ids[1 << 15];
    u32 hist[8] = { 0 }; unsigned long long hp[8] = { 0 };
    f3d_fn fn[3];
    if (!f) return 1;
    f3d_fn ref = f3d_pick(8); u32 dif[3][2] = { { 0 } };
    static u8 c8[1 << 17] __attribute__((aligned(64))), d8[1 << 17] __attribute__((aligned(64)));
    fn[0] = f3d_pick(9); fn[1] = f3d_pick(10); fn[2] = f3d_pick(11);
    *(u8 **)(rt + 0x24000) = vb;
    while (n < maxc) {
        struct rec *r = &R[n]; u32 rb, tb, pb, tail, f5; u8 *skip;
        if (fread(r->hd, 4, 16, f) != 16 || r->hd[0] != 0x33443346) break;
        rb = r->hd[2] << 11; tb = r->hd[11]; pb = r->hd[12]; f5 = r->hd[1] & 31;
        r->edge = malloc(2048); r->tex = malloc(tb + 64); r->pal = pb ? malloc(pb) : 0; r->cb = malloc(rb); r->db = malloc(rb); skip = malloc(rb);
        fread(r->edge, 1, 2048, f); fread(r->tex, 1, tb, f); if (pb) fread(r->pal, 1, pb, f);
        fread(r->cb, 1, rb, f); fread(r->db, 1, rb, f); fread(skip, 1, rb, f); fread(skip, 1, rb, f); fread(&tail, 4, 1, f); free(skip);
        if (f5 != 0x0e && f5 != 0x0a) { free(r->edge); free(r->tex); free(r->pal); free(r->cb); free(r->db); continue; }
        N16(r->poly, 2) = (u16)r->hd[5]; *(u32 *)(r->poly + 4) = r->hd[4]; *(u8 **)(r->poly + 0xc) = r->tc;
        *(u8 **)(r->tc + 0xc) = r->tex; *(u8 **)(r->tc + 0x10) = r->pal; N16(r->tc, 0x24) = r->hd[6]; N16(r->tc, 0x26) = r->hd[7]; r->tc[0x2e] = r->hd[8];
        for (k = 0; k < r->hd[2]; k++) { u32 w = N16(r->edge, 1584 + k * 4), b = w == 0 ? 0 : w <= 4 ? 1 : w <= 8 ? 2 : w <= 16 ? 3 : w <= 32 ? 4 : w <= 64 ? 5 : w <= 128 ? 6 : 7; hist[b]++; hp[b] += w; }
        n++;
    }
    printf("%u calls\nrows by length:", n);
    { static const char *nm[8] = { "0", "1-4", "5-8", "9-16", "17-32", "33-64", "65-128", "129+" }; for (i = 0; i < 8; i++) printf(" %s: %u (%llu px)", nm[i], hist[i], hp[i]); }
    printf("\n");
    for (u32 warm = 0; warm < 3; warm++) for (v = 0; v < 3; v++) {
        double A[3][4] = { { 0 } }, tot = 0; s64 *best = malloc(n * 8), bk[4]; double cost[8] = { 0 }; u32 cn[8] = { 0 }, cr[8] = { 0 }; unsigned long long cp[8] = { 0 };
        (void)bk; (void)A;
        for (i = 0; i < n; i++) best[i] = 1LL << 60;
        for (rep = 0; rep < 9; rep++) for (i = 0; i < n; i++) {
            struct rec *r = &R[i]; u32 rb = r->hd[2] << 11; s64 t;
            *(u32 *)(vb + 0x34d040) = r->hd[9]; *(u32 *)(vb + 0x34d044) = r->hd[10];
            if (warm) {   /* 1: texture, palette and edges already in the cache; 2: only the edges */
                volatile u32 s = 0; u32 q;
                for (q = 0; q < 2048; q += 32) s += r->edge[q];
                if (warm == 1) { memcpy(c, r->cb, rb); memcpy(d, r->db, rb); fn[v](rt, r->edge, r->poly, r->hd[2], (u32 *)c, (u32 *)d, (r->hd[1] & 31) == 0x0a, 0, ids); }
            }
            memcpy(c, r->cb, rb); memcpy(d, r->db, rb);
            t = now_ns(); fn[v](rt, r->edge, r->poly, r->hd[2], (u32 *)c, (u32 *)d, (r->hd[1] & 31) == 0x0a, 0, ids); t = now_ns() - t;
            if (t < best[i]) best[i] = t;
            if (!rep && !warm) {
                u32 y, x; memcpy(c8, r->cb, rb); memcpy(d8, r->db, rb);
                ref(rt, r->edge, r->poly, r->hd[2], (u32 *)c8, (u32 *)d8, (r->hd[1] & 31) == 0x0a, 0, ids);
                for (y = 0; y < r->hd[2]; y++) { u32 w = N16(r->edge, 1584 + y * 4); for (x = 0; x < 512; x++) dif[v][w > 16] += ((u32 *)c)[y * 512 + x] != ((u32 *)c8)[y * 512 + x] || ((u32 *)d)[y * 512 + x] != ((u32 *)d8)[y * 512 + x]; }
            }
        }
        for (i = 0; i < n; i++) {   /* by the average length of the rows of the call */
            u32 px = 0, rw = 0, a, b;
            for (k = 0; k < R[i].hd[2]; k++) { u32 w = N16(R[i].edge, 1584 + k * 4); px += w; rw += w != 0; }
            if (!rw) continue;
            a = px / rw; b = a <= 4 ? 1 : a <= 8 ? 2 : a <= 16 ? 3 : a <= 32 ? 4 : a <= 64 ? 5 : a <= 128 ? 6 : 7;
            cost[b] += best[i]; cn[b]++; cr[b] += rw; cp[b] += px; tot += best[i];
        }
        printf("[%s] v%d total %.2f ms; pixels different from DraStic: rows up to 16 %u, longer %u\n", warm == 1 ? "all warm" : warm ? "edges warm" : "cold", 9 + v, tot / 1e6, dif[v][0], dif[v][1]);
        for (i = 1; i < 8; i++) if (cn[i]) printf("   average row %-6s calls %5u rows %6u px %8llu: %7.2f ms, %6.0f ns/call %5.0f ns/row %5.1f ns/px\n", (const char *[]){ "", "1-4", "5-8", "9-16", "17-32", "33-64", "65-128", "129+" }[i], cn[i], cr[i], cp[i], cost[i] / 1e6, cost[i] / cn[i], cost[i] / cr[i], cost[i] / cp[i]);
        free(best);
    }
    return 0;
}
