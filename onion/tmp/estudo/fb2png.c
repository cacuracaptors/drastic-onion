/* fb2png in.fb out.png: 640x480 BGRA, upside down as the screen of the Mini is */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned u;
static u tab[256];
static u crc(u c, u8 *p, u n) { while (n--) c = tab[(c ^ *p++) & 255] ^ (c >> 8); return c; }
static void be(u8 *p, u v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void ck(FILE *f, const char *t, u8 *d, u n) { u8 b[8]; u c; be(b, n); memcpy(b + 4, t, 4); fwrite(b, 1, 8, f); if (n) fwrite(d, 1, n, f); c = crc(~0u, b + 4, 4); c = ~crc(c, d, n); be(b, c); fwrite(b, 1, 4, f); }
int main(int c, char **v)
{
    u i, k, x, y, a = 1, b = 0; for (i = 0; i < 256; i++) { u t = i; for (k = 0; k < 8; k++) t = t & 1 ? 0xedb88320 ^ (t >> 1) : t >> 1; tab[i] = t; }
    u8 *s = calloc(1, 1228800), *z = malloc(1000000), *p = z, h[13]; FILE *f = fopen(v[1], "rb"); fread(s, 1, 1228800, f); fclose(f);
    *p++ = 0x78; *p++ = 1;
    for (y = 0; y < 480; y++) { u n = 1921; u8 *r; *p++ = y == 479; *p++ = n; *p++ = n >> 8; *p++ = ~n; *p++ = (~n) >> 8; r = p; *p++ = 0;
        for (x = 0; x < 640; x++) { u8 *q = s + ((479 - y) * 640 + 639 - x) * 4; *p++ = q[2]; *p++ = q[1]; *p++ = q[0]; }
        for (; r < p; r++) { a = (a + *r) % 65521; b = (b + a) % 65521; } }
    be(p, b << 16 | a); p += 4;
    f = fopen(v[2], "wb"); fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); be(h, 640); be(h + 4, 480); h[8] = 8; h[9] = 2; h[10] = h[11] = h[12] = 0;
    ck(f, "IHDR", h, 13); ck(f, "IDAT", z, p - z); ck(f, "IEND", h, 0); fclose(f); return 0;
}
