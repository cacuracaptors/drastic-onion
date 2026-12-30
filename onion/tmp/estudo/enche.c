/* enche LIVRE_KB [SEGUNDOS]: takes video memory until only LIVRE_KB are free; gives it back after SEGUNDOS or on SIGTERM */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include "mi_sys.h"
static volatile int fim;
static void h(int s) { fim = 1; }
static unsigned livre(void)
{
    char l[256]; unsigned a, b, c; int chunk = 0; unsigned r = 0;
    FILE *f = fopen("/proc/mi_modules/mi_sys_mma/mma_heap_name0", "r");
    if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        if (strstr(l, "used_flag")) { chunk = 1; continue; }
        if (chunk && sscanf(l, "%x %x %u", &a, &b, &c) == 3 && c == 0 && b > r) r = b;
    }
    fclose(f);
    return r;                                   /* the biggest free piece */
}
int main(int c, char **v)
{
    unsigned alvo = atoi(v[1]) << 10, s = c > 2 ? atoi(v[2]) : 3600, i, l = 0; MI_PHY p = 0;
    signal(SIGTERM, h);
    if (MI_SYS_Init()) return 1;
    l = livre();
    if (l > alvo && MI_SYS_MMA_Alloc(NULL, (l - alvo) & ~4095u, &p)) p = 0;
    printf("enche: havia %u KB, sobra %u KB\n", l >> 10, livre() >> 10); fflush(stdout);
    for (i = 0; i < s * 10 && !fim; i++) usleep(100000);
    if (p) MI_SYS_MMA_Free(p);
    printf("enche: devolvi, sobra %u KB\n", livre() >> 10);
    MI_SYS_Exit();
    return 0;
}
