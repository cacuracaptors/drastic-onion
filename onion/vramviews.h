/* ------------------------------------------------------------------ 21. engine B on the hidden screen: what was left
   Its lines are not drawn (13.), but two things were still done for them every frame:
   - its views of the video memory: every 16 KB page whose bank changed was mapped again, one system call each (Mario Kart
     DS swaps them every frame: 3.8 pages, 0.09 ms, all of engine B). Now they are noted down, and mapped when engine B is
     drawn again (or the memory is reset, the only other place that maps them);
   - its sprites put in order (video_2d_reorder_obj, from start_frame): left to the flag DraStic itself uses to do it at the
     next line drawn.
   DSFAST_VRV=0 off, 2 = the views are compared with the memory they should show when engine B is drawn. */
#define FN_REMAP_VRAM   0x0800c17cu
#define FN_RESET_MEMORY 0x08016928u
#define FN_REORDER_OBJ  0x0804abd8u
static u32 vrv_tramp[4] __attribute__((aligned(16))), vrv_rst_tramp[4] __attribute__((aligned(16))),
           vrv_obj_tramp[4] __attribute__((aligned(16)));
static u32 vrv_off[256], vrv_last[256], vrv_todo[8], vrv_any, vrv_frames;   /* 8 views of 32 pages */
static u8 *vrv_mem;
#define VRV_ORIG ((int (*)(u8 *, u32, u32, u32))(void *)vrv_tramp)
#define VRV_B(v) (((v) & 4) && (v) < 16)   /* views 4-7 (BG) and 12-15 (sprites): engine B; 0-3 and 8-11: engine A */
static int vrv_hidden(const u8 *v2d)
{
    int h = hidden_screen();
    return h >= 0 && v2d && *(void *const *)(v2d + 0x1c) == *(void *const *)(DS_SCREENS + 28 * h + 4);
}
static void vrv_flush(void)
{
    u32 v, i, base;
    if (!vrv_any)
        return;
    vrv_any = 0;
    base = *(u32 *)(vrv_mem + 0xfc814);
    for (v = 0; v < 8; v++)
        for (i = 0; vrv_todo[v]; i++)
            if (vrv_todo[v] >> i & 1) {
                u32 page = ((v & 4) * 2 + 4 + (v & 3)) * 32 + i;
                vrv_todo[v] &= ~(1u << i);
                VRV_ORIG(vrv_mem, base + (page << 14), 0x4000, vrv_off[v * 32 + i]);
                vrv_done++;
            }
}
static int vrv_remap(u8 *mem, u32 addr, u32 size, u32 off)
{
    u32 i = (addr - *(u32 *)(mem + 0xfc814)) >> 14, view = i >> 5, k;
    if (!VRV_B(view) || size != 0x4000)
        return VRV_ORIG(mem, addr, size, off);
    k = (view >> 3) * 4 + (view & 3);
    vrv_last[k * 32 + (i & 31)] = off + 1;
    if (vrv_hidden(vrv_eb)) {
        vrv_mem = mem;
        vrv_off[k * 32 + (i & 31)] = off;
        vrv_todo[k] |= 1u << (i & 31);
        vrv_any = 1;
        vrv_n++;
        return 0;
    }
    vrv_todo[k] &= ~(1u << (i & 31));
    return VRV_ORIG(mem, addr, size, off);
}
/* before engine B draws a line */
static void vrv_before_draw(u32 line)
{
    vrv_flush();
    if (vrv_mode == 2 && line == 0 && vrv_mem) {
        u32 k, j, d, base = *(u32 *)(vrv_mem + 0xfc814), lin = *(u32 *)(vrv_mem + 0xfc810);
        for (k = 0; k < 256; k++)
            if (vrv_last[k]) {
                const u32 *a = (const u32 *)(base + ((((k >> 5 & 4) * 2 + 4 + (k >> 5 & 3)) * 32 + (k & 31)) << 14));
                const u32 *b = (const u32 *)(lin + vrv_last[k] - 1);
                for (j = d = 0; j < 4096; j++)
                    d |= a[j] ^ b[j];
                vrv_chk++;
                vrv_bad += d != 0;
            }
    }
}
static void vrv_reset(void *mem)
{
    u32 i;
    vrv_flush();
    for (i = 0; i < 256; i++)
        vrv_last[i] = 0;
    ((void (*)(void *))(void *)vrv_rst_tramp)(mem);
}
static void vrv_reorder(u8 *v2d)
{
    if (v2d[0x97]) {
        vrv_eb = v2d;
        if (vrv_mode == 2 && (u32)__builtin_return_address(0) == 0x08035d8cu)
            vrv_test = vrv_frames++ >> 6 & 1;
        if ((u32)__builtin_return_address(0) == 0x08035d8cu && vrv_hidden(v2d)) {
            v2d[0x96] = 1;
            vrv_obj++;
            return;
        }
    }
    ((void (*)(u8 *))(void *)vrv_obj_tramp)(v2d);
}
static void vrv_hook(u32 *t, u32 fn, void *to)
{
    t[0] = *(u32 *)fn;
    t[1] = *(u32 *)(fn + 4);
    t[2] = 0xe51ff004;
    t[3] = fn + 8;
    mprotect((void *)((u32)t & ~4095u), 8192, 7);
    flush_icache(t, t + 4);
    patch(fn, to);
}
static void vrv_init(void)
{
    const char *e = getenv("DSFAST_VRV");
    if (e)
        vrv_mode = e[0] - '0';
    if (!vrv_mode)
        return;
    if (*(u32 *)FN_REMAP_VRAM != 0xe16d41f4u || *(u32 *)(FN_REMAP_VRAM + 4) != 0xe1a04001u ||
        *(u32 *)FN_RESET_MEMORY != 0xe16d42f4u || *(u32 *)(FN_RESET_MEMORY + 4) != 0xe2804a1bu ||
        *(u32 *)FN_REORDER_OBJ != 0xe590300cu || *(u32 *)(FN_REORDER_OBJ + 4) != 0xe16d42f4u ||
        *(u32 *)0x08035d88u != 0xeb005392u) {
        vrv_mode = 0;
        return;
    }
    vrv_hook(vrv_tramp, FN_REMAP_VRAM, (void *)vrv_remap);
    vrv_hook(vrv_rst_tramp, FN_RESET_MEMORY, (void *)vrv_reset);
    vrv_hook(vrv_obj_tramp, FN_REORDER_OBJ, (void *)vrv_reorder);
}
