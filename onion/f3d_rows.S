/* The rows of the opaque, textured polygons in high and low resolution (f3d_fast.h), by hand: the same numbers as f3d_v8.h, bit by
 * bit. There: 4 passes with a buffer after each one, and GCC short of registers (constants read from the stack in every group of 8
 * pixels, copies between registers): ~220 instructions for 8 pixels with a light in several colours. Here: 2 passes, ~110.
 * Between them, one line of the cache for each group of 8 pixels:
 *   0 t (s16 x 8)   16 what passes the depth test (bytes)   24 what was drawn (bytes)   32 depths to write (u32 x 8)
 * Not the usual calling convention: r0-r12, lr and all of NEON are lost (f3d_fast.h says so to the compiler). */
    .syntax unified
    .arch armv7-a
    .fpu neon-vfpv4
    .arm
    .text

/* first pass: r0 depths of the picture, r1 groups, r2 how many, r3 dw, r4 polygon id << 24;
 * q0 = t(k) << 15 (4 pixels), q1 = the step to the next 4, q2 = the step of the step, q3 = w0 */
.macro ROWA name cmp
    .global \name
    .hidden \name
    .type \name, %function
    .p2align 4
\name:
    vdup.32     q8, r3
    vdup.32     q9, r4
1:
    vshrn.i32   d20, q0, #15
    pld         [r0, #128]
    vadd.i32    q0, q0, q1
    vld1.32     {d28-d31}, [r0]!
    vadd.i32    q1, q1, q2
    vshll.i16   q12, d20, #16
    vshrn.i32   d21, q0, #15
    vadd.i32    q0, q0, q1
    vadd.i32    q1, q1, q2
    vqdmulh.s32 q12, q12, q8
    vshll.i16   q13, d21, #16
    vbic.i32    q14, #0xff000000
    vqdmulh.s32 q13, q13, q8
    vbic.i32    q15, #0xff000000
    vadd.i32    q12, q12, q3
    subs        r2, r2, #1
    vadd.i32    q13, q13, q3
    \cmp        q14, q14, q12
    vorr        q12, q12, q9
    \cmp        q15, q15, q13
    vorr        q13, q13, q9
    vmovn.i32   d22, q14
    vmovn.i32   d23, q15
    vmovn.i16   d22, q11
    vmov.i32    d23, #0
    vst1.64     {d20-d23}, [r1 :64]!
    vst1.64     {d24-d27}, [r1 :64]!
    bgt         1b
    bx          lr
    .size \name, .-\name
.endm
    ROWA f3d_rowa_gt, vcgt.u32
    ROWA f3d_rowa_ge, vcge.u32

/* second pass: r0 groups, r1 colours, r2 depths of the picture, r3 = how many * 4, r4 = struct f3d_rc (f3d_fast.h).
 * Gives back in r3: 1 something was drawn, 2 a pixel in sight without a texel to draw */
#define RC_U0 0
#define RC_FOG 36
#define RC_FOGW 40
#define RC_DATA 48
#define RC_MODE 56
#define RC_WB 60
/* the light: (c + T + c T) >> 6 for the three colours, then the pixels put together again (d16 R, d18 G, d17 B, d19 A) */
.macro SHADE cr cg cb
    vaddl.u8    q14, \cr, d16
    vaddl.u8    q10, \cg, d18
    vmlal.u8    q14, \cr, d16
    vmlal.u8    q10, \cg, d18
    vaddl.u8    q11, \cb, d17
    vshrn.i16   d16, q14, #6
    vmlal.u8    q11, \cb, d17
    vshrn.i16   d18, q10, #6
    vorr        d19, d19, d30
    vshrn.i16   d17, q11, #6
    vzip.8      d18, d19
    vzip.8      d16, d17
    vzip.8      q8, q9
.endm
/* kind: 0 light at its full, 1 one colour, 2 several; pal: colours from a palette; gen: textures that stop at their edges or are mirrored */
.macro ROWB name kind pal gen
    .global \name
    .hidden \name
    .type \name, %function
    .p2align 4
\name:
1:  ldrd        r6, r7, [r0, #16]
    orrs        r12, r6, r7
    bne         2f
    sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    add         r1, r1, #32
    add         r2, r2, #32
    bge         1b
    bx          lr
2:  push        {r4, lr}
    mov         r12, r4
    vld1.32     {d4[], d5[]}, [r12]!
    vld1.32     {d6[], d7[]}, [r12]!
    vld1.16     {d2, d3}, [r12]!
    vld1.16     {d8[], d9[]}, [r12]!
    vld1.16     {d10[], d11[]}, [r12]!
  .if \kind == 2
    vld1.16     {d12[], d13[]}, [r12]!
    vld1.16     {d14[], d15[]}, [r12]!
    vld1.16     {d24[], d25[]}, [r12]!
  .elseif \kind == 1
    vld1.8      {d12[]}, [r12]!
    vld1.8      {d13[]}, [r12]!
    vld1.8      {d14[]}, [r12]!
  .endif
  .if \kind
    add         r12, r4, #RC_FOG
    vld1.8      {d30[]}, [r12]!
    vld1.8      {d31[]}, [r12]!
  .else
    add         r12, r4, #RC_FOGW
    vld1.32     {d12[], d13[]}, [r12]!
    vld1.32     {d30[], d31[]}, [r12]!
  .endif
    ldrd        r4, r5, [r4, #RC_DATA]
    b           4f
    .p2align 4
3:  ldrd        r6, r7, [r0, #16]
    orrs        r12, r6, r7
    beq         8f
4:  vld1.16     {d0, d1}, [r0 :64]
    pld         [r1, #64]
    vmull.s16   q8, d0, d2[0]
    vmull.s16   q9, d1, d2[0]
    vmull.s16   q10, d0, d2[1]
    vmull.s16   q11, d1, d2[1]
    vaddhn.i32  d16, q8, q2
    vaddhn.i32  d17, q9, q2
    vaddhn.i32  d18, q10, q3
    vaddhn.i32  d19, q11, q3
    vshr.s16    q8, q8, #3
    vshr.s16    q9, q9, #3
  .if \gen
    ldr         r12, [sp]
    ldr         r6, [r12, #RC_MODE]
    add         r12, r12, #RC_WB
    vld1.16     {d20[], d21[]}, [r12]!
    vld1.16     {d22[], d23[]}, [r12]
    tst         r6, #1
    beq         9f
    vmov.i16    q10, #0
    vmax.s16    q8, q8, q10
    vmin.s16    q8, q8, q4
    b           10f
9:  vtst.16     q10, q8, q10
    veor        q8, q8, q10
    vand        q8, q8, q4
10: tst         r6, #2
    beq         9f
    vmov.i16    q11, #0
    vmax.s16    q9, q9, q11
    vmin.s16    q9, q9, q5
    b           10f
9:  vtst.16     q11, q9, q11
    veor        q9, q9, q11
    vand        q9, q9, q5
10:
  .else
    vand        q8, q8, q4
    vand        q9, q9, q5
  .endif
    vmla.i16    q8, q9, d2[2]
    vmov        r6, r7, d16
    vmov        r8, r9, d17
  .if \pal
    uxtah       r10, r4, r6
    uxtah       r11, r4, r7
    uxtah       r12, r4, r8
    uxtah       lr, r4, r9
    ldrb        r10, [r10]
    ldrb        r6, [r4, r6, lsr #16]
    ldrb        r11, [r11]
    ldrb        r7, [r4, r7, lsr #16]
    ldrb        r12, [r12]
    ldr         r10, [r5, r10, lsl #2]
    ldr         r6, [r5, r6, lsl #2]
    ldrb        r8, [r4, r8, lsr #16]
    ldr         r11, [r5, r11, lsl #2]
    ldrb        lr, [lr]
    ldr         r7, [r5, r7, lsl #2]
    ldrb        r9, [r4, r9, lsr #16]
    ldr         r12, [r5, r12, lsl #2]
    ldr         r8, [r5, r8, lsl #2]
    ldr         lr, [r5, lr, lsl #2]
    ldr         r9, [r5, r9, lsl #2]
  .else
    uxth        r10, r6
    lsr         r6, r6, #16
    uxth        r11, r7
    lsr         r7, r7, #16
    ldr         r10, [r4, r10, lsl #2]
    uxth        r12, r8
    ldr         r6, [r4, r6, lsl #2]
    lsr         r8, r8, #16
    ldr         r11, [r4, r11, lsl #2]
    uxth        lr, r9
    ldr         r7, [r4, r7, lsl #2]
    lsr         r9, r9, #16
    ldr         r12, [r4, r12, lsl #2]
    ldr         r8, [r4, r8, lsl #2]
    ldr         lr, [r4, lr, lsl #2]
    ldr         r9, [r4, r9, lsl #2]
  .endif
    vmov        d16, r10, r6
    vmov        d17, r11, r7
    vmov        d18, r12, r8
    vldr        d21, [r0, #16]
    vmov        d19, lr, r9
  .if \kind
    vuzp.8      q8, q9                  /* q8 = R B R B..., q9 = G A G A... */
    vuzp.8      d16, d17
    vuzp.8      d18, d19
    vcgt.u8     d20, d19, d31
  .else
    vcgt.u32    q11, q8, q15
    vcgt.u32    q13, q9, q15
    vorr        q8, q8, q6
    vmovn.i32   d22, q11
    vorr        q9, q9, q6
    vmovn.i32   d23, q13
    vmovn.i16   d20, q11
  .endif
    vand        d20, d20, d21
    vmov        r6, r7, d20
    vstr        d20, [r0, #24]
  .if \kind == 2
    vqdmulh.s16 q11, q0, d3[0]
    vqdmulh.s16 q13, q0, d3[1]
    vqdmulh.s16 q14, q0, d3[2]
    vadd.i16    q11, q11, q6
    vadd.i16    q13, q13, q7
    vadd.i16    q14, q14, q12
    vshrn.i16   d0, q11, #3
    vshrn.i16   d1, q13, #3
    vshrn.i16   d26, q14, #3
  .endif
    and         r8, r6, r7
    cmn         r8, #1
    bne         7f
  .if \kind == 2
    SHADE       d0, d1, d26
  .elseif \kind == 1
    SHADE       d12, d13, d14
  .endif
    add         r12, r0, #32
    orr         r3, r3, #1
    vld1.64     {d20-d23}, [r12 :64]
    vst1.32     {d16-d19}, [r1]!
    vst1.32     {d20-d23}, [r2]!
6:  sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    bge         3b
    pop         {r4, pc}
8:  sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    add         r1, r1, #32
    add         r2, r2, #32
    bge         3b
    pop         {r4, pc}
7:  vbic        d21, d21, d20           /* only a part of them */
    orrs        r8, r6, r7
    vmov        r6, r7, d21
    orreq       r3, r3, #2
    beq         8b
    orrs        r6, r6, r7
    orr         r3, r3, #1
    orrne       r3, r3, #2
  .if \kind == 2
    SHADE       d0, d1, d26
  .elseif \kind == 1
    SHADE       d12, d13, d14
  .endif
    vldr        d20, [r0, #24]
    add         r12, r0, #32
    vmovl.s8    q10, d20
    vld1.32     {d26-d29}, [r1]
    vmovl.s16   q11, d21
    vmovl.s16   q10, d20
    vbit        q14, q9, q11
    vbit        q13, q8, q10
    vst1.32     {d26-d29}, [r1]!
    vld1.64     {d16-d19}, [r12 :64]
    vld1.32     {d26-d29}, [r2]
    vbit        q13, q8, q10
    vbit        q14, q9, q11
    vst1.32     {d26-d29}, [r2]!
    b           6b
    .size \name, .-\name
.endm
    ROWB f3d_rowb_w32, 0, 0, 0
    ROWB f3d_rowb_wp, 0, 1, 0
    ROWB f3d_rowb_w32g, 0, 0, 1
    ROWB f3d_rowb_wpg, 0, 1, 1
    ROWB f3d_rowb_c32, 1, 0, 0
    ROWB f3d_rowb_cp, 1, 1, 0
    ROWB f3d_rowb_c32g, 1, 0, 1
    ROWB f3d_rowb_cpg, 1, 1, 1
    ROWB f3d_rowb_g32, 2, 0, 0
    ROWB f3d_rowb_gp, 2, 1, 0
    ROWB f3d_rowb_g32g, 2, 0, 1
    ROWB f3d_rowb_gpg, 2, 1, 1
    .section .note.GNU-stack,"",%progbits
