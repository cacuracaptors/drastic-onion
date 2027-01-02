/* f3d_fast.h against f3d_v8.h on random polygons (rows_test fuzz N), and how long each takes (rows_test) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>
#include "../f3d_draw.c"
static u32 rx = 12345;
static u32 rn(void) { rx ^= rx << 13; rx ^= rx >> 17; rx ^= rx << 5; return rx; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e6 + t.tv_nsec / 1e3; }
static u32 cb[33 * 512], db[33 * 512], c[2][33 * 512], d[2][33 * 512], e32[1024], pal[256], tex32[65536], buf[16];
static u8 tex[65536], ids[33 * 512], id[2][33 * 512];
int main(int ac, char **av)
{
    u8 *rt = calloc(1, 0x30000), *v = calloc(1, 0x34e000), *edge = (u8 *)e32, poly[32] __attribute__((aligned(8))) = { 0 }, tc[64] __attribute__((aligned(8))) = { 0 };
    u32 it, bad = 0, taken = 0, px = 0, drawn = 0, k, big = 0;
    f3d_v8_init();
    if (mmap((void *)0x0aed0000, 0x20000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != (void *)0x0aed0000) return 1;
    for (k = 1; k <= 512; k++) { ((s32 *)0x0aedf120)[k] = (1 << 30) / k; ((s32 *)0x0aee0520)[k] = k == 1 ? 0x7fff0000 : (s32)(0x80000000u / k); }
    *(u8 **)(rt + 0x24000) = v;
    *(u8 **)(rt + 0x24004) = calloc(1, 0xa000);
    for (k = 0; k < 96; k++) (*(u8 **)(rt + 0x24004))[0x99b8 + k] = rn() & 63;
    *(u8 **)(poly + 12) = tc;
    *(u32 **)(tc + 16) = pal;
    if (ac > 1) {
        u32 nit = atoi(av[2]), kinds[6] = { 0 }, ka = 0;
        for (it = 0; it < nit; it++) {
            u32 h = 1 + rn() % 32, alpha = rn() & 1, kind = alpha ? 1 + rn() % 5 : rn() % 5 == 0 ? 4 + rn() % 2 : rn() % 3, zm = rn() % 3, small = !alpha && kind < 3 && (rn() & 1), fl = zm && (rn() & 1), wco = zm && (rn() & 1), flv = rn() & 0xffffff, holes = rn() & 1, lo = rn() & 1, W = 512 >> lo, pald = rn() & 1, easy = rn() & 1, ho[2], tw, th, i, toon;
            if (small) zm = fl = wco = 0;
            static unsigned short cut[64];
            int r0, r1;
            do { tw = 8u << rn() % 8; th = 8u << rn() % 8; } while (tw * th > 65536);
            if (!(it & 15)) {
                for (k = 0; k < 65536; k++) { tex[k] = rn(); tex32[k] = (rn() & 0x1f1f1f) | (easy || (rn() & 7) ? 31u << 24 : (rn() & 31) << 24); }
                for (k = 0; k < 256; k++) pal[k] = (rn() & 0x3f3f3f) | (easy || (rn() & 7) ? 31u << 24 : (rn() & 31) << 24);
            }
            *(unsigned short *)(poly + 2) = rn() & 15;
            *(u32 *)(poly + 4) = (rn() & ~0x4020u) | 31u << 16;
            toon = kind == 1 && !small && (rn() & 1);
            if (toon) *(u32 *)(poly + 4) = (*(u32 *)(poly + 4) & ~0x30u) | 0x20;
            if (alpha) {
                *(u32 *)(poly + 4) &= ~0x800u;
                if (rn() & 1) *(u32 *)(poly + 4) = (*(u32 *)(poly + 4) & ~0x1f0000u) | (1 + rn() % 31) << 16;
                for (k = 0; k < 33 * 512; k++) ids[k] = rn() & 1 ? (poly[7] & 63) : rn() & 63;
            }
            *(const u8 **)(tc + 12) = pald ? tex : (u8 *)tex32;
            if (kind >= 4) { *(u32 *)(poly + 4) &= ~0x30u; if (kind == 4 && (rn() & 1)) *(u32 *)(poly + 4) |= 0x20; toon = 0; }
            if (kind == 3) { *(u32 *)(poly + 4) |= 0x30; holes = 0; if (rn() & 1) *(u32 *)(poly + 4) &= ~0x3f000000u; }
            tc[0x2e] = pald; *(unsigned short *)(tc + 0x24) = tw; *(unsigned short *)(tc + 0x26) = th;
            *(u32 *)(v + 0x34d040) = rn() | (alpha ? 8 : 0); *(u32 *)(v + 0x34d044) = rn() & 1 ? 0 : rn() & 31;
            f3d_le_rt[0] = rn() & 1 ? rt : 0;
            f3d_rts[0] = 0; f3d_rts[1] = rt;
            for (k = 0; k < 1024; k++) e32[k] = rn();
            *(unsigned short *)(edge + 0x420) = rn() & 511; *(unsigned short *)(edge + 0x422) = rn() & 511; *(unsigned short *)(edge + 0x582) = rn() & 511;
            /* r 0..31 of the three colours of the rows: 0..511, and the differences so that they stay there */
            for (i = 0; i < 32; i++) {
                u32 n = rn() % 10 == 0 ? 0 : 1 + rn() % (rn() & 3 ? 40 : W - 1), x0;
                if (small) n = rn() % 9;
                x0 = rn() % (W - (small ? 8 : n) + 1);
                s32 w0 = rn() & 0xffffff, w1;
                switch (rn() & 3) { case 0: w1 = rn() & 0xffffff; break; case 1: w1 = w0; break;
                    default: w1 = w0 + (s32)((double)w0 / (n + 1) * 2.0 * ((rn() % 2001) / 1000.0 - 1.0)); }
                if (w1 > 0xffffff) w1 = 0xffffff;
                if (!w0) w0 = 1;
                if (w1 <= 0) w1 = 1;
                *(s32 *)(edge + i * 4) = w0; *(s32 *)(edge + 0xb0 + i * 4) = w1 - w0;
                if (i < 44) {
                    *(unsigned short *)(edge + 1408 + i * 4) = x0; *(unsigned short *)(edge + 1584 + i * 4) = n;
                    *(unsigned short *)(edge + 1760 + i * 4) = rn() % 4; *(unsigned short *)(edge + 1762 + i * 4) = rn() % 4;
                    if (kind == 2 || kind == 5) for (k = 0; k < 3; k++) {
                        u32 a = rn() & 511, b = rn() & 511, at = k < 2 ? 1056 + 2 * k : 1410, dt = k < 2 ? 1232 + 2 * k : 1586;
                        *(unsigned short *)(edge + at + i * 4) = a; *(unsigned short *)(edge + dt + i * 4) = b - a;
                    }
                }
                cut[i] = 0; cut[i + 32] = 0xffff;
                if (n > 8 && (rn() & 1)) { u32 a = (rn() % n) & ~7u, z = ((a + 8 + rn() % n) + 7) & ~7u; cut[i] = a; if (z < n) cut[i + 32] = z; }
                if (i < h) px += n;
            }
            f3d_cutp[0] = 0; f3d_cutp[1] = holes && (rn() & 1) ? cut : 0;
            for (k = 0; k < 33 * 512; k++) { cb[k] = rn() & 0x9f3f3f3f; db[k] = (rn() & 0xff000000) | (rn() & 3 ? 0xffffff : rn() & 0xffffff); }
            if (rn() & 1) for (k = 0; k < 33 * 512; k += 1) db[k] = (k >> 6) * 2654435761u >> 8 | (db[k] & 0xff000000);
            for (i = 0; i < 2; i++) { memcpy(c[i], cb, sizeof cb); memcpy(d[i], db, sizeof db); memcpy(id[i], ids, sizeof ids); }
            f3d_hole[0] = f3d_hole[1] = 1;
            if (small) { toon = holes = 0; f3d_cutp[1] = 0; }
            if (zm && !kind) { *(u32 *)(edge + 0x420) |= 0x01f801f8; *(unsigned short *)(edge + 0x582) |= 0x1f8; }
            if (zm == 2) { fl = wco = 1; }          /* 1: depth by Z; 2: one W */
            if (zm == 1) { holes = 0; f3d_cutp[1] = 0; for (k = 0; k < 32; k++) { s32 a = rn() & 0xffffff, q = rn() & 1 ? rn() & 0xffffff : a; *(s32 *)(edge + 0x160 + k * 4) = a; *(s32 *)(edge + 0x210 + k * 4) = q - a; } }
            if (toon) *(u32 *)(v + 0x34d040) &= ~2u;
            if (kind == 4) *(u32 *)(v + 0x34d040) &= ~2u;
            r0 = zm == 1 ? f3d_zxpick(9, lo)(rt, edge, poly, h, c[0], d[0], kind == 2 || kind == 5, alpha, id[0], kind > 2, 0, fl ? &flv : 0, wco) :
                 zm == 2 ? (holes ? f3d_xhpick(lo) : lo ? f3d_xpick_lo(9) : f3d_xpick(9))(rt, edge, poly, h, c[0], d[0], kind == 2 || kind == 5, alpha, id[0], kind > 2, &flv) : kind == 3 ? f3d_shpick(poly, lo)(rt, edge, poly, h, c[0], d[0], 0, 1, id[0], 1, 0) :
                 kind > 3 ? (holes ? f3d_xhpick(lo) : lo ? f3d_xpick_lo(9) : f3d_xpick(9))(rt, edge, poly, h, c[0], d[0], kind == 5, alpha, id[0], 1, 0) : toon ? (holes ? f3d_xhpick(lo) : lo ? f3d_xpick_lo(9) : f3d_xpick(9))(rt, edge, poly, h, c[0], d[0], 0, alpha, id[0], 0, 0) : alpha ? (holes ? f3d_hpick(0, lo) : lo ? f3d_pick_lo(9) : f3d_pick(9))(rt, edge, poly, h, c[0], d[0], kind == 2, 1, id[0]) : (kind ? f3d_litpick(kind == 2, holes, lo) : holes ? f3d_hpick(1, lo) : f3d_wpick(9, lo))(rt, edge, poly, h, c[0], d[0], kind == 2, 0, ids);
            ho[0] = f3d_hole[1];
            f3d_hole[0] = f3d_hole[1] = 1;
            r1 = f3d_fast(rt, edge, poly, h, c[1], d[1], kind, holes, lo, alpha, id[1], fl ? &flv : 0, wco, small ? -1 : zm == 1);
            ho[1] = f3d_hole[1];
            if (r1 < 0) { big++; continue; }
            taken++; kinds[kind]++;
            for (k = 0; k < 33 * 512; k++) drawn += d[0][k] != db[k] || c[0][k] != cb[k];
            ka += alpha;
            if (!r0 != !r1 || ho[0] != ho[1] || memcmp(c[0], c[1], sizeof cb) || memcmp(d[0], d[1], sizeof db) || memcmp(id[0], id[1], sizeof ids)) {
                if (bad++ < 6) {
                    for (k = 0; k < 33 * 512 && c[0][k] == c[1][k] && d[0][k] == d[1][k]; k++) ;
                    printf("it %u small %u zm %u fl %u wco %u alpha %u kind %u holes %u lo %u pal %u rep %u tw %u th %u h %u cut %d | volta %d %d, furo %u %u | ponto %u,%u de linha x0 %u n %u: cor %08x %08x prof %08x %08x antes %08x\n", it, small, zm, fl, wco, alpha, kind, holes, lo, pald,
                           poly[2], tw, th, h, f3d_cutp[1] != 0, r0, r1, ho[0], ho[1], k / W, k % W, *(unsigned short *)(edge + 1408 + k / W * 4), *(unsigned short *)(edge + 1584 + k / W * 4), c[0][k], c[1][k], d[0][k], d[1][k], db[k]);
                }
            }
        }
        printf("%u poligonos (%u %u %u %u %u %u; translucidos %u), %u pontos, %u desenhados, %u nao pegos: %u DIFERENTES\n", taken, kinds[0], kinds[1], kinds[2], kinds[3], kinds[4], kinds[5], ka, px, drawn, big, bad);
        return bad != 0;
    }
    {
        if (ac == 1) {                   /* the small ones: f3d_tiny.h x f3d_fast.h; and how much of the time is the memory (few rows: all in the first cache) */
            static const u32 Wt[] = { 1, 2, 3, 4, 5, 6, 8, 24, 120, 24, 120, 24, 120, 200 }, Ht[] = { 8, 8, 8, 8, 8, 8, 8, 2, 2, 8, 8, 31, 31, 31 };
            u32 i, q, f, h, n, rep, j, z;
            for (k = 0; k < 65536; k++) tex32[k] = (rn() & 0x3f3f3f) | 31u << 24;
            *(u32 *)(poly + 4) = 31u << 16; *(unsigned short *)(poly + 2) = 3; *(unsigned short *)(tc + 0x24) = *(unsigned short *)(tc + 0x26) = 64;
            *(const u8 **)(tc + 12) = (u8 *)tex32; tc[0x2e] = 0; *(u32 *)(v + 0x34d040) = 32;
            for (i = 0; i < 14; i++) for (z = 0; z < 2; z++) {
                double best[2] = { 1e18, 1e18 };
                n = Wt[i]; h = Ht[i]; rep = 60000 / (n * h) + 1;
                if (z && i > 6) continue;
                for (k = 0; k < h; k++) {
                    *(s32 *)(edge + k * 4) = 0x100000; *(s32 *)(edge + 0xb0 + k * 4) = 0x800;
                    *(unsigned short *)(edge + 1408 + k * 4) = 40 + k; *(unsigned short *)(edge + 1584 + k * 4) = n;
                    *(u32 *)(edge + 704 + k * 4) = k * 16 << 16; *(u32 *)(edge + 880 + k * 4) = n * 6 | n << 16;
                    *(u32 *)(edge + 1056 + k * 4) = 300 | 200 << 16; *(u32 *)(edge + 1232 + k * 4) = 100 | 50 << 16;
                    *(unsigned short *)(edge + 1410 + k * 4) = 250; *(unsigned short *)(edge + 1586 + k * 4) = 20; *(u32 *)(edge + 1760 + k * 4) = 1 | 1 << 16;
                }
                for (k = 0; k < 33 * 512; k++) db[k] = 0xffffff;
                for (q = 0; q < 9; q++) for (f = 0; f < 2; f++) {
                    double a = now();
                    for (j = 0; j < rep; j++) {
                        *(u32 *)edge = 0x100000 - j * 16 - 16;
                        for (k = 1; k < h; k++) *(u32 *)(edge + k * 4) = *(u32 *)edge;
                        if (f || i > 6) f3d_fast(rt, edge, poly, h, cb, db, z ? 1 : 2, 0, 0, 0, ids, 0, 0, i > 6 ? 0 : -1);
                        else f3d_hand_small = 0, f3d_tiny(rt, edge, poly, h, cb, db, z ? 1 : 2, 0);
                    }
                    a = now() - a;
                    if (a < best[f]) best[f] = a;
                    for (k = 0; k < 33 * 512; k++) db[k] = 0xffffff;
                }
                printf("pequenos %s: %u linhas de %u: tiny %.0f -> fast %.0f ns por linha (%.1f por ponto)\n", z ? "uma cor" : "varias", h, n, best[0] * 1e3 / rep / h, best[1] * 1e3 / rep / h, best[1] * 1e3 / rep / h / n);
            }
            *(u32 *)(v + 0x34d040) = 0;
        }
        static const u32 W[] = { 6, 12, 24, 48, 120 };
        u32 kind, w, p, hid, q, f, al;
        for (k = 0; k < 65536; k++) { tex[k] = rn(); tex32[k] = (rn() & 0x3f3f3f) | 31u << 24; }
        for (k = 0; k < 256; k++) pal[k] = (rn() & 0x3f3f3f) | 31u << 24;
        *(u32 *)(poly + 4) = 31u << 16;
        *(unsigned short *)(poly + 2) = 3;
        *(unsigned short *)(tc + 0x24) = *(unsigned short *)(tc + 0x26) = 64;
        *(u32 *)(v + 0x34d040) = 8;
        for (al = 0; al < 3; al++) for (hid = 0; hid < 2; hid++) for (p = 0; p < 2; p++) for (kind = al > 0; kind < 3; kind++) for (w = 0; w < 5; w++) {
            if (getenv("DW") && (al || hid || p || kind != 1)) continue;       /* DW: how much w changes along the row */
            double best[2] = { 1e18, 1e18 };
            u32 n = W[w], h = 22, rep = 100000 / (n * h) + 1;
            *(const u8 **)(tc + 12) = p ? tex : (u8 *)tex32;
            tc[0x2e] = p;
            *(u32 *)(poly + 4) = al == 1 ? 1u << 24 | 15u << 16 : 31u << 16;
            for (k = 0; k < 65536; k++) tex32[k] = (tex32[k] & 0xffffff) | (al == 2 && (k & 4) ? 9u : 31u) << 24;
            for (k = 0; k < 256; k++) pal[k] = (pal[k] & 0xffffff) | (al == 2 && (k & 4) ? 9u : 31u) << 24;
            for (k = 0; k < h; k++) {
                *(s32 *)(edge + k * 4) = 0x100000; *(s32 *)(edge + 0xb0 + k * 4) = getenv("DW") ? (s32)strtol(getenv("DW"), 0, 0) : 0x800;
                *(unsigned short *)(edge + 1408 + k * 4) = 40 + k; *(unsigned short *)(edge + 1584 + k * 4) = n;
                *(u32 *)(edge + 704 + k * 4) = k * 16 << 16; *(u32 *)(edge + 880 + k * 4) = n * 6 | n << 16;
                *(u32 *)(edge + 1056 + k * 4) = 300 | 200 << 16; *(u32 *)(edge + 1232 + k * 4) = 100 | 50 << 16;
                *(unsigned short *)(edge + 1410 + k * 4) = 250; *(unsigned short *)(edge + 1586 + k * 4) = 20;
            }
            *(unsigned short *)(edge + 0x420) = 300; *(unsigned short *)(edge + 0x422) = 200; *(unsigned short *)(edge + 0x582) = 250;
            for (k = 0; k < 33 * 512; k++) db[k] = hid && (k & 16) ? 0x1000 : 0xffffff;       /* hid: half of the groups behind */
            for (q = 0; q < 7; q++) for (f = 0; f < 2; f++) {
                double t = 0;
                u32 i;
                for (i = 0; i < rep; i++) {
                    memcpy(d[0], db, 22 * 2048);
                    memset(ids, 0, 22 * 512);
                    double a = now();
                    if (f) f3d_fast(rt, edge, poly, h, cb, d[0], kind, 1, 0, al > 0, ids, 0, 0, 0);
                    else if (al) f3d_hpick(0, 0)(rt, edge, poly, h, cb, d[0], kind == 2, 1, ids);
                    else (kind ? f3d_litpick(kind == 2, 1, 0) : f3d_hpick(1, 0))(rt, edge, poly, h, cb, d[0], kind == 2, 0, ids);
                    t += now() - a;
                }
                if (t < best[f]) best[f] = t;
            }
            printf("%s %s %s %s linhas de %3u: %5.1f -> %5.1f ns por ponto (%+.0f%%)\n", al == 0 ? "opaco     " : al == 1 ? "translucid" : "misturado ", hid ? "metade escondida" : "tudo a vista    ", p ? "paleta " : "32 bits",
                   kind == 0 ? "luz cheia   " : kind == 1 ? "uma cor     " : "varias cores", n, best[0] * 1e3 / rep / (n * h), best[1] * 1e3 / rep / (n * h), 100 * (best[1] / best[0] - 1));
        }
    }
    return 0;
}
