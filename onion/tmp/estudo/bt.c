/* bt: os botoes de verdade durante uma gravacao do DraStic, para repetir o que foi feito DENTRO do nosso menu (a gravacao do
   DraStic nao guarda isso). O jogo para no menu: o contador de quadros fica parado, e e assim que se sabe quais botoes sao dele.
     bt grava PID ARQ    anota cada aperto com o quadro e a hora, ate o DraStic fechar
     bt toca  PID ARQ    espera cada menu abrir e aperta os botoes nos mesmos tempos
   clang --target=armv7a-linux-gnueabihf -mfloat-abi=hard -mfpu=neon -O2 -ffreestanding -fno-builtin -nostdlib -static -fuse-ld=lld -o bt bt.c */
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
struct ev { int s, us; u16 type, code; int val; };
struct rec { u32 q, ms; int code, val; };
static long sc(long n, long a, long b, long c, long d, long e, long f) {
    register long r7 __asm__("r7") = n, r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c, r3 __asm__("r3") = d, r4 __asm__("r4") = e, r5 __asm__("r5") = f;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5) : "memory"); return r0; }
#define rd(f, b, n) sc(3, f, (long)(b), n, 0, 0, 0)
#define wr(f, b, n) sc(4, f, (long)(b), n, 0, 0, 0)
#define op(p, fl) sc(5, (long)(p), fl, 0644, 0, 0, 0)
static int pid, mem;
static u32 ms(void) { int t[2]; sc(263, 1, (long)t, 0, 0, 0, 0); return (u32)t[0] * 1000u + (u32)t[1] / 1000000u; }   /* / constante: sem libgcc */
static void dorme(int m) { int t[2]; t[0] = 0; t[1] = m * 1000000; sc(162, (long)t, 0, 0, 0, 0, 0); }
static u32 quadro(void) { u32 v = 0; sc(180, mem, (long)&v, 4, 0, 0x083f4000, 0); return v; }        /* pread64 */
static int vivo(void) { return sc(37, pid, 0, 0, 0, 0, 0) == 0; }
static void poe(const char *p, const char *v, int n) { int f = op(p, 1); if (f >= 0) { wr(f, v, n); sc(6, f, 0, 0, 0, 0, 0); } }
static int num(const char *s) { int n = 0; while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0'; return n; }
static void diz(const char *t, u32 v) { char b[80]; int n = 0, k; u32 d; char x[12]; while (*t) b[n++] = *t++; k = 0; do { d = v / 10; x[k++] = '0' + (v - d * 10); v = d; } while (v); while (k) b[n++] = x[--k]; b[n++] = '\n'; wr(1, b, n); }
static struct rec r[8192];
#define POLL "/sys/class/input/event0/device/poll"
static int ef;
static void aperta(int code, int val) { struct ev e[2] = { { 0, 0, 1, (u16)code, val }, { 0, 0, 0, 0, 0 } }; wr(ef, e, sizeof(e)); }
int principal(long *sp) {
    int argc = sp[0], n = 0, i, j, k; char **argv = (char **)(sp + 1); char p[32] = "/proc/"; const char *a; int f;
    if (argc < 4) return 1;
    pid = num(argv[2]); for (i = 6, a = argv[2]; *a; ) p[i++] = *a++; for (a = "/mem"; *a; ) p[i++] = *a++; p[i] = 0;
    mem = op(p, 0); if (mem < 0) return 2;
    if (argv[1][0] == 'g') {
        ef = op("/dev/input/event0", 0); f = op(argv[3], 1 | 0100 | 01000); if (ef < 0 || f < 0) return 3;
        while (vivo()) {
            struct { int fd; short e, r; } pf = { 0, 1, 0 }; struct ev e[16]; pf.fd = ef;
            if (sc(168, (long)&pf, 1, 500, 0, 0, 0) <= 0) continue;
            k = rd(ef, e, sizeof(e)) >> 4;
            for (i = 0; i < k; i++) if (e[i].type == 1 && e[i].val != 2) { struct rec x; x.q = quadro(); x.ms = ms(); x.code = e[i].code; x.val = e[i].val; wr(f, &x, sizeof(x)); n++; }
        }
        diz("apertos anotados: ", n); return 0;
    }
    ef = op("/dev/input/event0", 1); f = op(argv[3], 0); if (ef < 0 || f < 0) return 3;
    n = rd(f, r, sizeof(r)) >> 4;
    for (i = 0; i < n; i = j) {
        u32 q, q0, t0;
        for (j = i + 1; j < n && r[j].q == r[i].q; j++) { }
        if (r[j - 1].ms - r[i].ms < 300) continue;                  /* no jogo o quadro anda: isto nao e menu */
        while (vivo() && (q = quadro()) + 40 < r[i].q) dorme(20);
        for (q0 = quadro(), t0 = ms(), k = 0; vivo() && ms() - t0 < 200 && ms() - t0 + k < 100000; ) {     /* parado por 200 ms: aberto */
            dorme(10); q = quadro();
            if (q != q0) { q0 = q; t0 = ms(); if (q > r[i].q + 12) { k = 1; break; } }
        }
        if (!vivo()) break;
        poe(POLL, "0", 1);
        if (k) {                                                    /* a repeticao nao abriu: a combinacao que ele apertou */
            diz("abri pela combinacao, quadro ", q0);
            for (k = i; k > 0 && r[i].ms - r[k - 1].ms < 2000; k--) { }
            for (; k < i; k++) { aperta(r[k].code, r[k].val); dorme(60); }
            dorme(300);
        }
        diz("menu no quadro ", quadro()); diz("  gravado no quadro ", r[i].q); diz("  apertos ", j - i);
        t0 = ms();
        for (k = i; k < j && vivo(); k++) { while (ms() - t0 < r[k].ms - r[i].ms) dorme(4); aperta(r[k].code, r[k].val); }
        dorme(150); poe(POLL, "10", 2);                             /* os botoes de verdade voltam, e soltam o que sobrou */
    }
    return 0;
}
__asm__(".arm\n.global _start\n_start: mov r0, sp\n bic sp, sp, #7\n bl principal\n mov r7, #1\n svc 0\n");
void *memcpy(void *d, const void *s, u32 n) { u8 *x = d; const u8 *y = s; while (n--) *x++ = *y++; return d; }
void *memset(void *d, int c, u32 n) { u8 *x = d; while (n--) *x++ = c; return d; }
