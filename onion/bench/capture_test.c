/* capture.h against DraStic's own two functions, run from its file: capture_test <drastic> <lines> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <arm_neon.h>
typedef unsigned char u8; typedef unsigned int u32;
#include "../capture.h"
static u32 s0 = 12345; static u32 rn(void) { s0 ^= s0 << 13; s0 ^= s0 >> 17; s0 ^= s0 << 5; return s0; }
static double ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e9 + t.tv_nsec; }
typedef void fn(const u8 *, unsigned short *, const unsigned short *, const u8 *);
int main(int ac, char **av)
{
    static u8 o[64] __attribute__((aligned(16))), a[1024] __attribute__((aligned(64)));
    static unsigned short b[256] __attribute__((aligned(64))), d[2][272] __attribute__((aligned(64)));
    fn *old[2] = { (fn *)0x080488d0, (fn *)0x08048a48 }, *new_[2] = { cap_blended, cap_blended_3d };
    int fd = open(av[1], O_RDONLY);
    u32 N = atoi(av[2]), it, i, bad = 0, k;
    u8 *m = mmap((void *)0x08000000, 0x100000, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    if (ac < 3 || m != (u8 *)0x08000000 || pread(fd, m, 0x100000, 0) < 1) return 1;
    __builtin___clear_cache((char *)m, (char *)m + 0x100000);
    for (it = 0; it < N; it++) {
        u32 none = !(rn() & 3);
        k = it & 1;
        *(unsigned short *)(o + 40) = rn() & 1 ? 256 : 128;
        o[48] = rn() % 17; o[49] = rn() % 17;
        if (o[48] == 16 && !o[49]) o[49] = 1;
        *(u32 *)(o + 32) = !none;
        for (i = 0; i < 1024; i++) a[i] = k && (i & 3) == 3 ? rn() : rn() & 63;
        for (i = 0; i < 256; i++) b[i] = rn();
        memset(d, 0x5a, sizeof d);
        old[k](o, d[0], none ? 0 : b, a);
        new_[k](o, d[1], none ? 0 : b, a);
        bad += memcmp(d[0], d[1], sizeof d[0]) != 0;
    }
    printf("%u lines, different %u\n", N, bad);
    o[48] = 9; o[49] = 7; *(unsigned short *)(o + 40) = 256; *(u32 *)(o + 32) = 1;
    for (k = 0; k < 2; k++) {
        double t = ns(), u;
        for (i = 0; i < 20000; i++) old[k](o, d[0], b, a);
        t = ns() - t; u = ns();
        for (i = 0; i < 20000; i++) new_[k](o, d[1], b, a);
        u = ns() - u;
        printf("%s: %.0f -> %.0f ns per line\n", k ? "3D alone" : "the line", t / 20000, u / 20000);
    }
    return 0;
}
