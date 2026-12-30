import re
s=open('/home/claude/estudo_esc/dsfast.c').read(); o=open('/home/claude/estudo_samp/dsfast.c').read()
# amostrador
a=o.index('/* ------------------------------------------------------------------ sampling profiler'); b=o.index('    close(fd);\n}\n\n',o.index('static void samp_write(void)\n{'))+len('    close(fd);\n}\n\n')
samp=o[a:b]
def rep(x,y,n=1):
    global s
    assert s.count(x)==n,(x,s.count(x)); s=s.replace(x,y)
i=o.index('    samp_frame();'); ctx=o[:i].rstrip('\n').split('\n')[-1]; print('ctx frame:',ctx)
i2=o.index('    samp_write();'); ctx2=o[:i2].rstrip('\n').split('\n')[-1]; print('ctx write:',ctx2)
i3=o.rindex('    samp_setup();'); ctx3=o[:i3].rstrip('\n').split('\n')[-1]; print('ctx setup:',ctx3)
print(o[i3-300:i3+100]); print(o[i-300:i+60]); print(o[i2-200:i2+80])
rep('static void alt_follow(void *sys);\nvoid dsfast_system_frame_sync','static void samp_frame(void);\nstatic void samp_write(void);\nstatic void alt_follow(void *sys);\nvoid dsfast_system_frame_sync')
rep('        rep_set = F(sys, SKIP_NEXT) = 0;\n    frame_sync(sys, work_us);','        rep_set = F(sys, SKIP_NEXT) = 0;\n    samp_frame();\n    frame_sync(sys, work_us);')
w='''/* what goes back to DraStic: polygons by kind, lines by reason */
static u32 esc_p[2][4][128][4], esc_r[8], esc_ln[24][2];
static u64 esc_lt[24];
static s64 esc_ns(void) { struct timespec t; clock_gettime(1, &t); return (s64)t.tv_sec * 1000000000 + t.tv_nsec; }
'''
rep('static void write_log(void)\n{',w+'static void write_log(void)\n{')
rep('    if (!f)\n        return;\n    clock_gettime(1, &ts);\n','''    samp_write();
    if (!f)
        return;
    {
        u32 a, b, c;
        for (a = 0; a < 2; a++) for (b = 0; b < 4; b++) for (c = 0; c < 128; c++) {
            u32 *e = esc_p[a][b][c];
            if (e[0])
                log_printf(f, "ESC poly lo %u kind %u flags %02x: n %u rows %u px %u us %u\\n", a, b, c, e[0], e[1], e[2], e[3]);
        }
        log_printf(f, "ESC tex: kind %u, no cache %u, size %u, z/w %u, other %u\\n", esc_r[1], esc_r[3], esc_r[4], esc_r[5], esc_r[6]);
        for (a = 0; a < 24; a++)
            if (esc_ln[a][0])
                log_printf(f, "ESC line %c%u: n %u us %u\\n", a < 12 ? 'A' : 'B', a % 12, esc_ln[a][0], (u32)(esc_lt[a] >> 10));
    }
    clock_gettime(1, &ts);
''')
# linhas: 0 feitas por nos (dentro da funcao), 1-7 motivo, 8 3D translucido, 9 baixa
rep('''    ((void (*)(u8 *, u8 *, u32, u8 *))(void *)hide_tramp)(v2d, dst, line, cap);
    if (k2_y >= 0 && !v2d[0x97])
        k2_after(v2d, dst);''','''    {
        u32 w0 = 0, i, q = 10, f0 = l2x_fall, d0 = l2x_full + l2x_mix, ow[8];
        s64 t0 = esc_ns();
        (void)w0;
        for (i = 0; i < 8; i++) ow[i] = l2x_why[i];
        ((void (*)(u8 *, u8 *, u32, u8 *))(void *)hide_tramp)(v2d, dst, line, cap);
        if (!v2d[0x97]) {
            if (l2x_full + l2x_mix != d0) q = 0;
            else if (l2x_fall != f0) q = 8;
            else for (i = 1; i < 8; i++) if (l2x_why[i] != ow[i]) q = i;
        }
        q += v2d[0x97] ? 12 : 0;
        esc_ln[q][0]++;
        esc_lt[q] += (u64)(esc_ns() - t0);
    }
    if (k2_y >= 0 && !v2d[0x97])
        k2_after(v2d, dst);''')
rep('''    if (ext < 0) {
        ((fl4_fn)(void *)(lo ? fl1_tramp : fl4_tramp))(rt, edge, poly, scan, height, buf, pixels, flags, a8, a9);
        return;
    }
    if (f3d_mode == 3''','''    if (ext < 0) {
        u32 k = (*(u32 *)(poly + 4) >> 4) & 3, *e = esc_p[lo][k][flags & 127], r, px = 0;
        s64 t0 = esc_ns();
        for (r = 0; r < height; r++) px += *(unsigned short *)(edge + 1584 + r * 4);
        ((fl4_fn)(void *)(lo ? fl1_tramp : fl4_tramp))(rt, edge, poly, scan, height, buf, pixels, flags, a8, a9);
        t0 = esc_ns() - t0;
        __sync_fetch_and_add(&e[0], 1); __sync_fetch_and_add(&e[1], height); __sync_fetch_and_add(&e[2], px); __sync_fetch_and_add(&e[3], (u32)(t0 + 500) / 1000);
        r = (flags & 2) ? (u32)f3d_check(rt, poly, 1) : 0;
        if (!r) r = (flags & 8) && (flags & 0x30) && (flags & 0x30) != 0x30 ? 5 : 6;
        __sync_fetch_and_add(&esc_r[r & 7], 1);
        return;
    }
    if (f3d_mode == 3''')
j=s.index('    if (steal3d_on)\n        hid_setup();\n    gl_setup();'); s=s[:j]+'    samp_setup();\n'+s[j:]
k=s.rindex('__attribute__((constructor))',0,j)
s=s[:k]+samp+s[k:]
open('/home/claude/estudo_esc/dsfast.c','w').write(s)
