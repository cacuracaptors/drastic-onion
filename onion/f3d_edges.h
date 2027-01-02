/* render_polygon_setup_edge_markers (0x080714d0): how many pixels at each end of a row belong to the outline of the polygon
   (the ones that are not under or over the next rows), 8 rows at a time. s: as above, from the first row that is drawn;
   flags: 1 there is a row above the first one, 2 there is one below the last one */
HIDDEN void f3d_edge_marks(u8 *s, int n, u32 flags)
{
    const unsigned short *x = (unsigned short *)(s + 0x580), *w = (unsigned short *)(s + 0x630);
    unsigned short *o = (unsigned short *)(s + 0x6e0);
    const uint16x8_t one = vdupq_n_u16(1);
    uint16x8_t cx = vld2q_u16(x).val[0], ce = vld2q_u16(w).val[0], px, pe;   /* ce: width, then end */
    uint16x8_t cw = ce;
    int i;
    if (flags & 1) {
        px = vld1q_dup_u16(x - 2);
        pe = vaddq_u16(px, vld1q_dup_u16(w - 2));
    } else {                            /* (DraStic's: the width of the SECOND row) */
        px = vdupq_lane_u16(vget_low_u16(cx), 0);
        pe = vaddq_u16(px, vdupq_lane_u16(vget_low_u16(cw), 1));
    }
    ce = vaddq_u16(cw, cx);
    for (i = 0; i < n; i += 8) {
        uint16x8_t nx0 = vld2q_u16(x + 2 * i + 16).val[0], nw0 = vld2q_u16(w + 2 * i + 16).val[0], ne0 = vaddq_u16(nx0, nw0);
        uint16x8_t nx = vextq_u16(cx, nx0, 1), ne = vextq_u16(ce, ne0, 1);
        uint16x8_t qx = vextq_u16(px, cx, 7), qe = vextq_u16(pe, ce, 7);
        uint16x8x2_t r;
        /* (signed comparisons: an end of 0 minus 1 is below all) */
        int16x8_t l = vmaxq_s16(vmaxq_s16(vreinterpretq_s16_u16(vaddq_u16(cx, one)), vreinterpretq_s16_u16(nx)), vreinterpretq_s16_u16(qx));
        int16x8_t e = vminq_s16(vminq_s16(vreinterpretq_s16_u16(vsubq_u16(ce, one)), vreinterpretq_s16_u16(ne)), vreinterpretq_s16_u16(qe));
        r.val[0] = vminq_u16(cw, vsubq_u16(vreinterpretq_u16_s16(l), cx));
        r.val[1] = vminq_u16(cw, vsubq_u16(ce, vreinterpretq_u16_s16(e)));
        vst2q_u16(o + 2 * i, r);
        px = cx;
        pe = ce;
        cx = nx0;
        cw = nw0;
        ce = ne0;
    }
    if (!(flags & 2) && n > 0) {
        o[2 * n - 2] = (unsigned short)(w[2 * n - 2] + 1);
        o[2 * n - 1] = 0;
    }
}
