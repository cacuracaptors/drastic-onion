f='/home/claude/estudo_ig/dsfast.c'; s=open(f).read()
def rep(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a[:60]); s=s.replace(a,b)
rep('#include "hidden.h"\nstatic void dsfast_render_bins_4x(u8 *rt)\n{','''#include "hidden.h"
/* ESTUDO: faixas com os mesmos poligonos da imagem anterior (1) ou da de antes dela (2) */
static k2_sum ig_h[12][2], ig_g[2];
static u32 ig_us[4], ig_n[4], ig_cost, ig_calls1, ig_reg, ig_px;
static volatile u32 ig_tex;
static void ig_list(k2_sum *s, u8 *v, u8 *g, u32 sel, u32 bin, int alpha)
{
    unsigned short *l = (unsigned short *)(v + (alpha ? 0x28fcf0 : 0x283cc0) + bin * 0x1004);
    u32 n = *(u32 *)((u8 *)l + 0x1000), i;
    const u8 *verts = g + sel * 0x18004 + 0x9a9c, *base = g + sel * 0xa004 + (alpha ? 0x4daac : 0x39aa4);
    k2_add(s, &n, 4);
    for (i = 0; i < n && i < 2048; i++) {
        const u8 *p = base + (u32)l[i] * 20;
        u32 w[4];
        w[0] = ((u32 *)p)[0]; w[1] = ((u32 *)p)[1]; w[2] = ((u32 *)p)[2]; w[3] = ((u32 *)p)[3] ^ ((u32)*(unsigned short *)(p + 16) << 16);
        k2_add(s, w, 16);
        k2_add(s, verts + (u32)*(const unsigned short *)(p + 18) * 16, (w[2] & 15) * 16);
    }
}
static int ig_bin(u8 *rt, u32 bin)
{
    u8 *v = *(u8 **)(rt + 0x24000), *g = *(u8 **)(rt + 0x24004), *r = v + 0x34d000;
    u32 sel = g[0x9a88] ^ 1u, c = thread_us();
    k2_sum s;
    int k;
    __builtin_memset(&s, 0, sizeof s);
    k2_add(&s, r + 0x40, 0x14);
    ig_list(&s, v, g, sel, bin, 0);
    ig_list(&s, v, g, sel, bin, 1);
    k = k2_same(&s, &ig_h[bin][0]) ? 1 : k2_same(&s, &ig_h[bin][1]) ? 2 : 0;
    ig_h[bin][1] = ig_h[bin][0];
    ig_h[bin][0] = s;
    __sync_fetch_and_add(&ig_cost, thread_us() - c);
    return k;
}
static void ig_write(void *f)
{
    log_printf(f, "IGUAL faixas: novas %u (%u us), iguais a anterior %u (%u us), iguais a 2 antes %u (%u us); custo da soma %u us; chamadas inteiras %u; texturas criadas %u\\n",
               ig_n[0], ig_us[0], ig_n[1], ig_us[1], ig_n[2], ig_us[2], ig_cost, ig_calls1, ig_tex);
}
static void dsfast_render_bins_4x(u8 *rt)
{
    int ig;''')
rep('''    if (orig_inter <= 1) {
        orig(rt);''','''    if (orig_inter <= 1) {
        ig_calls1++;
        orig(rt);''')
rep('''        bin = bin_order[bin];
        c = thread_us();''','''        bin = bin_order[bin];
        ig = ig_bin(rt, bin);
        c = thread_us();''')
rep('''        bin_us[bin] = thread_us() - c;
''','''        bin_us[bin] = thread_us() - c;
        __sync_fetch_and_add(&ig_n[ig], 1);
        __sync_fetch_and_add(&ig_us[ig], bin_us[bin]);
''')
rep('static void write_log(void)\n{','static void ig_write(void *f);\nstatic void write_log(void)\n{')
rep('    hid_write(f);\n','    hid_write(f);\n    ig_write(f);\n')
open(f,'w').write(s)
