/* The places: the same as going one by one through the list (each polygon passes the farther ones before it, until one that is
   nearer, one that keeps its place, or one it meets that already meets another), 8 at a time. rank: place of each one so far;
   flag: 1 one that it met went ahead of it, 2 it meets one that is before it. */
struct hsoa { unsigned short x0[HID_MAX + 8], x1[HID_MAX + 8], y0[HID_MAX + 8], y1[HID_MAX + 8], rank[HID_MAX + 8], flag[HID_MAX + 8]; u32 w0[HID_MAX + 8], w1[HID_MAX + 8]; };
static void hid_place(struct hsoa *o, u32 i, u32 start, u32 *held, u32 *moved)
{
    const u32 aw0 = o->w0[i], aw1 = o->w1[i];
    uint16x8_t ax0 = vdupq_n_u16(o->x0[i]), ax1 = vdupq_n_u16(o->x1[i]), ay0 = vdupq_n_u16(o->y0[i]), ay1 = vdupq_n_u16(o->y1[i]), one = vdupq_n_u16(1), two = vdupq_n_u16(2);
    uint32x4_t vw0 = vdupq_n_u32(aw0), vw1 = vdupq_n_u32(aw1);
    uint16x8_t K1 = vdupq_n_u16(0), K2 = K1, vk, any = K1;
    uint16x4_t m;
    unsigned short meet[HID_MAX + 8] __attribute__((aligned(16)));
    u32 j, k, k1, k2;
    o->rank[i] = (unsigned short)i;
    o->flag[i] = 0;
    if (!i)
        return;
    for (j = i; j & 7; j++) {                /* the ones after it in the last group: far away from everything */
        o->x0[j] = 0xffff;
        o->w0[j] = 0xffffffffu;
        o->rank[j] = 0;
        o->flag[j] = 0;
    }
    for (j = 0; j < i; j += 8) {
        uint32x4_t b0 = vld1q_u32(o->w0 + j), b1 = vld1q_u32(o->w0 + j + 4);
        uint16x8_t near_ = vcombine_u16(vmovn_u32(vcleq_u32(b0, vw0)), vmovn_u32(vcleq_u32(b1, vw0))),
                   mt = vcombine_u16(vmovn_u32(vcleq_u32(b0, vw1)), vmovn_u32(vcleq_u32(b1, vw1))), r = vaddq_u16(vld1q_u16(o->rank + j), one);
        mt = vandq_u16(mt, vandq_u16(vandq_u16(vcleq_u16(vld1q_u16(o->x0 + j), ax1), vcleq_u16(ax0, vld1q_u16(o->x1 + j))),
                                     vandq_u16(vcleq_u16(vld1q_u16(o->y0 + j), ay1), vcleq_u16(ay0, vld1q_u16(o->y1 + j)))));
        vst1q_u16(meet + j, mt);
        K1 = vmaxq_u16(K1, vandq_u16(near_, r));
        K2 = vmaxq_u16(K2, vandq_u16(vbicq_u16(vandq_u16(mt, vtstq_u16(vld1q_u16(o->flag + j), two)), near_), r));
    }
    m = vpmax_u16(vpmax_u16(vget_low_u16(K1), vget_high_u16(K1)), vpmax_u16(vget_low_u16(K2), vget_high_u16(K2)));
    k1 = vget_lane_u16(m, 0) > vget_lane_u16(m, 1) ? vget_lane_u16(m, 0) : vget_lane_u16(m, 1);
    k2 = vget_lane_u16(m, 2) > vget_lane_u16(m, 3) ? vget_lane_u16(m, 2) : vget_lane_u16(m, 3);
    if (k1 < start)
        k1 = start;
    k = k1;
    if (k2 > k1) {
        k = k2;
        ++*held;
    }
    *moved += k != i;
    vk = vdupq_n_u16((unsigned short)k);
    for (j = 0; j < i; j += 8) {
        uint16x8_t r = vld1q_u16(o->rank + j), after = vcgeq_u16(r, vk), mt = vld1q_u16(meet + j);
        uint16x8_t w = vcombine_u16(vmovn_u32(vcgeq_u32(vld1q_u32(o->w1 + j), vw0)), vmovn_u32(vcgeq_u32(vld1q_u32(o->w1 + j + 4), vw0)));
        vst1q_u16(o->flag + j, vorrq_u16(vld1q_u16(o->flag + j), vandq_u16(vandq_u16(mt, after), one)));
        vst1q_u16(o->rank + j, vsubq_u16(r, after));
        any = vorrq_u16(any, vbicq_u16(vandq_u16(mt, w), after));
    }
    o->rank[i] = (unsigned short)k;
    o->flag[i] = vget_lane_u64(vreinterpret_u64_u16(vorr_u16(vget_low_u16(any), vget_high_u16(any))), 0) ? 2 : 0;
}
