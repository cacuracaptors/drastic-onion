/* perfil AMOSTRAS MAPAS SIMBOLOS [n]: onde as amostras de DSFAST_SAMPLE caem, por funcao. SIMBOLOS: "D|L hex nome", em ordem */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned u;
static struct { u a; char *n; } sy[2][20000]; static int ns[2];
static struct { u a, b; char n[40]; int lib; } mp[2000]; static int nm;
static struct { char *n; u c; } fn[4000]; static int nf;
static char *look(int k, u a) { int l = 0, h = ns[k] - 1; while (l < h) { int m = (l + h + 1) / 2; if (sy[k][m].a <= a) l = m; else h = m - 1; } return ns[k] ? sy[k][l].n : "?"; }
static void add(char *n) { int i; for (i = 0; i < nf; i++) if (fn[i].n == n || !strcmp(fn[i].n, n)) { fn[i].c++; return; } if (nf < 4000) { fn[nf].n = strdup(n); fn[nf++].c = 1; } }
static int cmp(const void *a, const void *b) { return (int)((const u *)b)[1] - (int)((const u *)a)[1]; }
int main(int c, char **v)
{
    char l[1024], k, nome[256]; u a, b, n, i, t[64], tc[64], nt = 0, libb = 0, top = c > 4 ? atoi(v[4]) : 14; FILE *f = fopen(v[3], "r"); u *s;
    if (c < 4 || !f) return 1;
    while (fscanf(f, " %c %x %255s", &k, &a, nome) == 3) { int q = k == 'L'; if (ns[q] < 20000) { sy[q][ns[q]].a = a; sy[q][ns[q]++].n = strdup(nome); } }
    fclose(f); if (!(f = fopen(v[2], "r"))) return 1;
    while (fgets(l, sizeof l, f)) { char p[8] = "", *q; if (sscanf(l, "%x-%x %7s", &a, &b, p) != 3 || nm >= 2000) continue;
        q = strrchr(l, '/'); mp[nm].a = a; mp[nm].b = b; if (q) { snprintf(mp[nm].n, 40, "[%s", q + 1); mp[nm].n[strcspn(mp[nm].n, "\n")] = 0; } else strcpy(mp[nm].n, strstr(l, "[") ? "[sistema" : "[JIT/anon");
        mp[nm].lib = q && !strncmp(q + 1, "libdsfast", 9); if (mp[nm].lib && !libb) libb = a; nm++; }
    fclose(f); if (!(f = fopen(v[1], "rb")) || fread(&n, 4, 1, f) != 1) return 1;
    s = malloc(n * 12); n = fread(s, 12, n, f);
    for (i = 0; i < n; i++) { u j; for (j = 0; j < nt && t[j] != s[3 * i + 2]; j++); if (j == nt) { if (nt == 64) continue; t[nt] = s[3 * i + 2]; tc[nt++] = 0; } tc[j]++; }
    printf("%u amostras\n", n);
    for (u j = 0; j < nt; j++) { if (tc[j] * 40 < n) continue; nf = 0;
        for (i = 0; i < n; i++) { u pc = s[3 * i]; int m; if (s[3 * i + 2] != t[j]) continue;
            if (pc >= 0x08000000 && pc < 0x0815a000) { add(look(0, pc)); continue; }
            for (m = 0; m < nm && !(pc >= mp[m].a && pc < mp[m].b); m++);
            if (m == nm) add("?"); else if (mp[m].lib) { char z[300]; snprintf(z, 300, "*%s", look(1, pc - libb)); add(z); } else add(mp[m].n); }
        qsort(fn, nf, sizeof fn[0], cmp); printf("T%u %.1f%%:", j, 100.0 * tc[j] / n);
        for (i = 0; i < (u)nf && i < top; i++) printf(" %s %.1f", fn[i].n, 100.0 * fn[i].c / n); printf("\n"); }
    return 0;
}
