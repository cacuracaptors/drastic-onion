import os; os.chdir('/home/claude/rc2/onion')
s=open('line2x.h').read()
def r(a,b):
    global s
    assert s.count(a)>=1,a[:60]; s=s.replace(a,b,1)
r('''    if (bad)
        l2x_bad++;
''','''    if (bad) {
        l2x_bad++;
        if (dg_n < 24 && (l2x_bad < 5 || !(l2x_bad % 97))) {
            u32 *q = dg[dg_n++], n = 0, k = 0, c;
            for (i = 1023; i >= 0; i--) {
                u32 *D = i < 512 ? (u32 *)dst + i : (u32 *)(dst + pitch) + i - 512;
                if (*D != l2x_ref[i]) { n++; k = (u32)i; }
            }
            c = (k & 511) >> 1;
            q[0] = k; q[1] = n; q[2] = k < 512 ? ((u32 *)dst)[k] : ((u32 *)(dst + pitch))[k - 512]; q[3] = l2x_ref[k];
            q[4] = dg_f; q[5] = dg_t; q[6] = dg_on; q[7] = dg_path; q[8] = dg_line; q[9] = *(unsigned short *)(v + 132);
            q[10] = dg_p3[(k >> 9) * 512 + (k & 1) * 256 + c]; q[11] = l2x_pl[c] | l2x_pl[256 + c] << 8 | l2x_pl[512 + c] << 16; q[12] = l2x_m[c] | l2x_t2[c] << 8;
        }
    }
''')
r('static int l2x_ref_on;\n','static int l2x_ref_on;\nstatic u32 dg[24][13], dg_n, dg_f, dg_t, dg_on, dg_path, dg_line;\nstatic const u32 *dg_p3;\nvoid dg_write(void *f) { u32 i, j; for (i = 0; i < dg_n; i++) { log_printf(f, "DIF"); for (j = 0; j < 13; j++) log_printf(f, " %x", dg[i][j]); log_printf(f, "\\n"); } }\n')
S='dg_f = sp[28 / 4]; dg_t = sp[44 / 4]; dg_on = sp[140 / 4]; dg_line = sp[92 / 4]; dg_p3 = p3; '
r('    /* where the 3D would show if it were everywhere */\n','    '+S+'dg_path = 1;\n')
r('        l2x_ntr++;\n        i = dsfast','        l2x_ntr++; dg_path = 2;\n        i = dsfast')
r('        l2x_nfx++;\n','        l2x_nfx++; '+S+'dg_path = 3;\n')
open('line2x.h','w').write(s)
d=open('dsfast.c').read()
d=d.replace('static void write_log(void)\n{','extern void dg_write(void *f);\nstatic void write_log(void)\n{',1).replace('    hid_write(f);\n','    hid_write(f);\n    dg_write(f);\n',1)
open('dsfast.c','w').write(d)
