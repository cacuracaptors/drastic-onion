/* t along a row where w changes too much for the parabola (f3d_v8.h says why this is enough): 4 pixels at once, and their differences */
#ifndef F3D_CUBIC
#ifdef F3D_NO_CUBIC
#define F3D_CUBIC(N, AD, WL) 0
#else
#define F3D_CUBIC(N, AD, WL) ((N) > 8 && ((N) <= 64 ? (AD) << 2 : (N) <= 128 ? (AD) * 5 : (AD) << 3) <= (WL))
#endif
static inline __attribute__((always_inline)) void f3d_cubic(float w0f, float dwf, u32 n, u32 kfrom, int32x4_t *pt, int32x4_t *pd, int32x4_t *pe, int32x4_t *pf)
{
    static const float j0[4] = { 0, 1, 2, 3 }, j1[4] = { 4, 5, 6, 7 }, s0[4] = { 0, 1, 4, 9 }, s1[4] = { 16, 25, 36, 49 }, c0_[4] = { 0, 1, 8, 27 }, c1_[4] = { 64, 125, 216, 343 };
    float in = f3d_inv[n], e = dwf / __builtin_fmaf(0.5f, dwf, w0f), t, G, b, a, in2, A, B, C, C96, S;
    float32x4_t f0, f1, ee;
    int32x4_t T, D, E, F;
#define F3D_ALONE(X) __asm__("" : "+t"(X))          /* (not joined to the next operation: the same bits as by hand) */
    t = e * e; F3D_ALONE(t);
    t = t * 0.0429f; F3D_ALONE(t);
    G = __builtin_fmaf(e, t, e);
    b = G * e; F3D_ALONE(b);
    a = __builtin_fmaf(b, -0.5f, G);
    in2 = in * in; F3D_ALONE(in2);
    A = 1.0f - a; F3D_ALONE(A); A = A * in; F3D_ALONE(A);
    B = a - b; F3D_ALONE(B); B = B * in2; F3D_ALONE(B);
    C = b * in; F3D_ALONE(C); C = C * in2; F3D_ALONE(C);
    C96 = C * 96.0f; F3D_ALONE(C96);
    S = B * 32.0f; F3D_ALONE(S);
    S = __builtin_fmaf(C96, 4.0f, S);
    f0 = vmulq_n_f32(vld1q_f32(j0), A); f0 = vmlaq_n_f32(f0, vld1q_f32(s0), B); f0 = vmlaq_n_f32(f0, vld1q_f32(c0_), C);
    f1 = vmulq_n_f32(vld1q_f32(j1), A); f1 = vmlaq_n_f32(f1, vld1q_f32(s1), B); f1 = vmlaq_n_f32(f1, vld1q_f32(c1_), C);
    ee = vmlaq_n_f32(vdupq_n_f32(S), vld1q_f32(j0), C96);
    T = vcvtq_n_s32_f32(f0, 30);
    D = vsubq_s32(vcvtq_n_s32_f32(f1, 30), T);
    E = vcvtq_n_s32_f32(ee, 30);
    F = vcvtq_n_s32_f32(vdupq_n_f32(C96 * 4.0f), 30);
    if (kfrom) {                      /* m steps of 4 further on, the same as adding m times */
        s32 m = (s32)(kfrom >> 2), m2 = m * (m - 1) / 2, m3 = m2 * (m - 2) / 3;
        T = vmlaq_n_s32(vmlaq_n_s32(vmlaq_n_s32(T, D, m), E, m2), F, m3);
        D = vmlaq_n_s32(vmlaq_n_s32(D, E, m), F, m2);
        E = vmlaq_n_s32(E, F, m);
    }
    *pt = T; *pd = D; *pe = E; *pf = F;
}
/* rows of more than 256 pixels: in steps of 8, or the third difference, rounded to 1 / 2^30, would add up to too much. q: the two halves of 8 pixels, their
   first and second differences, and the third one, the same for all */
static inline __attribute__((always_inline)) void f3d_cubic8(float w0f, float dwf, u32 n, u32 kfrom, int32x4_t *q)
{
    static const float j1[4][4] = { { 0, 1, 2, 3 }, { 4, 5, 6, 7 }, { 8, 9, 10, 11 }, { 12, 13, 14, 15 } }, j2[4][4] = { { 0, 1, 4, 9 }, { 16, 25, 36, 49 }, { 64, 81, 100, 121 }, { 144, 169, 196, 225 } },
                       j3[4][4] = { { 0, 1, 8, 27 }, { 64, 125, 216, 343 }, { 512, 729, 1000, 1331 }, { 1728, 2197, 2744, 3375 } };
    float in = f3d_inv[n], e = dwf / __builtin_fmaf(0.5f, dwf, w0f), t, G, b, a, in2, A, B, C, C96, S;
    u32 i;
    t = e * e; F3D_ALONE(t);
    t = t * 0.0429f; F3D_ALONE(t);
    G = __builtin_fmaf(e, t, e);
    b = G * e; F3D_ALONE(b);
    a = __builtin_fmaf(b, -0.5f, G);
    in2 = in * in; F3D_ALONE(in2);
    A = 1.0f - a; F3D_ALONE(A); A = A * in; F3D_ALONE(A);
    B = a - b; F3D_ALONE(B); B = B * in2; F3D_ALONE(B);
    C = b * in; F3D_ALONE(C); C = C * in2; F3D_ALONE(C);
    C96 = C * 384.0f; F3D_ALONE(C96);
    S = B * 128.0f; F3D_ALONE(S);
    S = __builtin_fmaf(C96, 8.0f, S);
    for (i = 0; i < 4; i++) {
        float32x4_t f = vmulq_n_f32(vld1q_f32(j1[i]), A);
        f = vmlaq_n_f32(f, vld1q_f32(j2[i]), B);
        f = vmlaq_n_f32(f, vld1q_f32(j3[i]), C);
        q[i] = vcvtq_n_s32_f32(f, 30);
    }
    q[2] = vsubq_s32(q[2], q[0]);
    q[3] = vsubq_s32(q[3], q[1]);
    for (i = 0; i < 2; i++)
        q[4 + i] = vcvtq_n_s32_f32(vmlaq_n_f32(vdupq_n_f32(S), vld1q_f32(j1[i]), C96), 30);
    q[6] = vcvtq_n_s32_f32(vdupq_n_f32(C96 * 8.0f), 30);
    if (kfrom) {
        s32 m = (s32)(kfrom >> 3), m2 = m * (m - 1) / 2, m3 = m2 * (m - 2) / 3;
        for (i = 0; i < 2; i++) {
            q[i] = vmlaq_n_s32(vmlaq_n_s32(vmlaq_n_s32(q[i], q[2 + i], m), q[4 + i], m2), q[6], m3);
            q[2 + i] = vmlaq_n_s32(vmlaq_n_s32(q[2 + i], q[4 + i], m), q[6], m2);
            q[4 + i] = vmlaq_n_s32(q[4 + i], q[6], m);
        }
    }
}
static inline __attribute__((always_inline)) void f3d_cubic8_step(int32x4_t *q)
{
    u32 i;
    for (i = 0; i < 2; i++) {
        q[i] = vaddq_s32(q[i], q[2 + i]);
        q[2 + i] = vaddq_s32(q[2 + i], q[4 + i]);
        q[4 + i] = vaddq_s32(q[4 + i], q[6]);
    }
}
#endif
