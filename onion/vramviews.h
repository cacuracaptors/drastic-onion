/* ------------------------------------------------------------------ 21. views of the video memory
   Before drawing, video_render_scanlines maps every 16 KB page of the 2D engines' views whose bank changed
   (remap_address_region_vram: one system call per page, 1.3% of the emulation thread in Mario Kart DS).
   DSFAST_VRV: 1 = a page that already shows that memory is not mapped again; 2 = counted and compared, all are mapped;
   3 = counted and timed only. */
#define FN_REMAP_VRAM 0x0800c17cu
static u32 vrv_tramp[4] __attribute__((aligned(16)));
static u32 vrv_last[1024], vrv_base;
#define VRV_ORIG ((int (*)(u8 *, u32, u32, u32))(void *)vrv_tramp)
static int vrv_remap(u8 *mem, u32 addr, u32 size, u32 off)
{
    u32 base = *(u32 *)(mem + 0xfc814), i = (addr - base) >> 14, same;
    int r;
    s64 t = 0;
    if (base != vrv_base) {              /* (a new start: nothing is known) */
        for (r = 0; r < 1024; r++)
            vrv_last[r] = ~0u;
        vrv_base = base;
    }
    if (i >= 1024 || size != 0x4000) {
        vrv_out++;
        return VRV_ORIG(mem, addr, size, off);
    }
    same = vrv_last[i] == off;
    vrv_n++;
    vrv_same += same;
    if (vrv_mode >= 2) {
        vrv_view[(i >> 5) & 31]++;
        vrv_vsame[(i >> 5) & 31] += same;
        if (same && vrv_mode == 2) {
            const u32 *a = (const u32 *)addr, *b = (const u32 *)(*(u32 *)(mem + 0xfc810) + off);
            u32 k, d = 0;
            for (k = 0; k < 4096; k++)
                d |= a[k] ^ b[k];
            if (d)
                vrv_bad++;
        }
        t = mono_us();
    } else if (same)
        return 0;
    r = VRV_ORIG(mem, addr, size, off);
    vrv_last[i] = off;
    if (t)
        vrv_us += (u32)(mono_us() - t);
    return r;
}
static void vrv_init(void)
{
    const char *e = getenv("DSFAST_VRV");
    if (e)
        vrv_mode = e[0] - '0';
    if (!vrv_mode)
        return;
    if (*(u32 *)FN_REMAP_VRAM != 0xe16d41f4u || *(u32 *)(FN_REMAP_VRAM + 4) != 0xe1a04001u) {
        vrv_mode = 0;
        return;
    }
    vrv_tramp[0] = *(u32 *)FN_REMAP_VRAM;
    vrv_tramp[1] = *(u32 *)(FN_REMAP_VRAM + 4);
    vrv_tramp[2] = 0xe51ff004;
    vrv_tramp[3] = FN_REMAP_VRAM + 8;
    mprotect((void *)((u32)vrv_tramp & ~4095u), 8192, 7);
    flush_icache(vrv_tramp, vrv_tramp + 4);
    patch(FN_REMAP_VRAM, (void *)vrv_remap);
}
