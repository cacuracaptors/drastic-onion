/* small_test: section 23 (small.h) against DraStic's own functions, random and edge values. Usage: small_test drastic [n] */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <elf.h>
#include <time.h>
typedef unsigned char u8; typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned long long u64;
#define SMALL_TEST
#include "../small.h"
extern void __aeabi_ldivmod(void), __aeabi_idiv(void), __aeabi_idivmod(void);
static u32 x = 12345; static u32 rnd(void) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static u32 val(void) { static const u32 e[] = { 0, 1, 2, 0xffffffff, 0x80000000, 0x7fffffff, 0x10000, 0xffff, 0x1000 }; u32 k = rnd() % 5; return k == 0 ? e[rnd() % 9] : k == 1 ? rnd() >> (rnd() & 31) : k == 2 ? (u32)((s32)rnd() >> (rnd() & 31)) : k == 3 ? 0 : rnd(); }
static s64 now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
int main(int c, char **v)
{
    FILE *f = fopen(v[1], "rb"); static u8 b[8 << 20]; u32 i, k, n = c > 2 ? atoi(v[2]) : 1000000, bad = 0, bad2 = 0; Elf32_Ehdr *h = (void *)b; Elf32_Phdr *p; int un = 0;
    fread(b, 1, sizeof b, f); p = (void *)(b + h->e_phoff);
    for (i = 0; i < h->e_phnum; i++) if (p[i].p_type == PT_LOAD) {
        u32 a = p[i].p_vaddr & ~4095u, z = (p[i].p_vaddr + p[i].p_filesz + 4095) & ~4095u;
        if (mmap((void *)a, z - a, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != (void *)a) { perror("mmap"); return 1; }
        memcpy((void *)p[i].p_vaddr, b + p[i].p_offset, p[i].p_filesz);
    }
    *(u32 *)0x0815a2d4 = (u32)__aeabi_ldivmod; *(u32 *)0x0815a360 = (u32)__aeabi_idiv; *(u32 *)0x0815a31c = (u32)__aeabi_idivmod;
    __builtin___clear_cache((char *)0x08004000, (char *)0x08160000);
    void (*oa)(u8 *) = (void *)FN_ADPCM_BLOCK, (*od)(u8 *) = (void *)FN_MEMORY_DIVIDE;
    adpcm_table((short *)ADPCM_STEPS, (signed char *)ADPCM_STEPS + 0xb8);
    adpcm_tramp[0] = div_tramp[0] = 0xe51ff004; adpcm_tramp[1] = FN_ADPCM_BLOCK; div_tramp[1] = FN_MEMORY_DIVIDE;   /* (not patched here) */
    mprotect((void *)((u32)adpcm_tramp & ~4095u), 8192, 7); __builtin___clear_cache((char *)adpcm_tramp, (char *)(div_tramp + 4));
    static u8 A[256] __attribute__((aligned(8))), B[256] __attribute__((aligned(8))), snd[4096];
    for (i = 0; i < 4096; i++) snd[i] = rnd();
    for (i = 0; i < n; i++) {
        if (!(i & 15)) { for (k = 0; k < 256; k++) A[k] = rnd(); *(u8 **)(A + 0x98) = snd; *(u32 *)(A + 0x90) = (rnd() & 0xfff) & ~7u; A[0xb4] = rnd() % 89; if (!(rnd() & 7)) *(short *)(A + 0xae) = (rnd() & 1) ? -32768 : 32767; memcpy(B, A, 256); if (!(rnd() & 3)) for (k = 0; k < 4096; k++) snd[k] = (rnd() & 3) ? 0x77 << ((rnd() & 1) * 0) | (rnd() & 0x88) : rnd(); }
        oa(A); adpcm_block(B); if (memcmp(A, B, 256)) { bad++; memcpy(B, A, 256); }
        *(u32 *)(A + 0x90) &= 0x1fff; if (*(u32 *)(A + 0x90) > 8000) *(u32 *)(A + 0x90) = 0; *(u32 *)(B + 0x90) = *(u32 *)(A + 0x90);
    }
    u8 *M = calloc(1, 0x100000), *N = calloc(1, 0x100000);
    for (i = 0; i < n; i++) {
        u32 w[5] = { rnd(), val(), val(), val(), val() }; if (!(rnd() & 3)) w[2] = (s32)w[1] >> 31; if (rnd() & 1) w[4] = (s32)w[3] >> 31;
        u8 *q[2] = { M, N };
        for (k = 0; k < 2; k++) { u8 *io = q[k] + 0x1b000; *(unsigned short *)(io + 0x2c0) = w[0]; memcpy(io + 0x2d0, w + 1, 16); q[k][0xfc81c] = 0; }
        if ((w[0] & 3) && w[1] == 0 && w[2] == 0x80000000u && w[3] == 0xffffffffu) continue;   /* (-2^63 / -1) */
        od(M); mem_divide(N);
        if (memcmp(M + 0x1b2c0, N + 0x1b2c0, 48) || M[0xfc81c] != N[0xfc81c]) { if (bad2++ < 5) printf("div modo %u n %08x%08x d %08x%08x q %llx %llx r %llx %llx\n", w[0] & 3, w[2], w[1], w[4], w[3], *(s64 *)(M + 0x1b2e0), *(s64 *)(N + 0x1b2e0), *(s64 *)(M + 0x1b2e8), *(s64 *)(N + 0x1b2e8)); memcpy(N + 0x1b2c0, M + 0x1b2c0, 48); }
    }
    printf("som: %u blocos, %u diferentes; divisao: %u, %u diferentes\n", n, bad, n, bad2);
    for (k = 0; k < 5; k++) {   /* time */
        s64 t[5]; u32 md = k < 3 ? k == 2 : 1; static u32 nn[256][4]; for (i = 0; i < 256; i++) { nn[i][0] = rnd(); nn[i][1] = k == 1 ? 0 : k > 2 ? rnd() >> 12 : (s32)nn[i][0] >> 31; nn[i][2] = rnd() >> (rnd() % 20 + 2); nn[i][3] = 0; }
        if (k == 1) md = 1;
        #define RUN(fn) { s64 a = now(); for (i = 0; i < 200000; i++) { u8 *io = M + 0x1b000; *(unsigned short *)(io + 0x2c0) = md; memcpy(io + 0x2d0, nn[i & 255], 16); fn(M); } t[un++] = now() - a; }
        un = 0; RUN(od) RUN(mem_divide)
        for (i = 0; i < 4096; i++) snd[i] = rnd();
        *(u8 **)(A + 0x98) = snd;
        { s64 a = now(); for (i = 0; i < 200000; i++) { *(u32 *)(A + 0x90) = (i * 8) & 4095; A[0xb4] = 40; oa(A); } t[2] = now() - a; }
        { s64 a = now(); for (i = 0; i < 200000; i++) { *(u32 *)(A + 0x90) = (i * 8) & 4095; A[0xb4] = 40; adpcm_block(A); } t[3] = now() - a; }
        printf("divisao %s: %.0f -> %.0f ns; bloco de som: %.0f -> %.0f ns\n", k == 0 ? "32/32" : k > 2 ? "64/32 grande" : "64/32", t[0] / 2e5, t[1] / 2e5, t[2] / 2e5, t[3] / 2e5);
    }
    return 0;
}
