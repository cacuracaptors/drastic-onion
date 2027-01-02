/* The rows of the textured polygons in high and low resolution (f3d_fast.h), by hand: the same numbers as f3d_v8.h, bit by bit.
 * There: 4 passes with a buffer after each one, and GCC short of registers (constants read from the stack in every group of 8 pixels,
 * copies between registers): ~220 instructions for 8 pixels with a light in several colours, and ~350 cycles to begin each row.
 * Here: 2 passes, ~110 instructions. Between them, one line of the cache for each group of 8 pixels:
 *   0 t (s16 x 8)   16 what passes the depth test (bytes)   24 what was drawn (bytes)   32 depths to write (u32 x 8)
 * f3d_run_<kind><32|p>[g](struct f3d_rc *): kind w light at its full, c one colour, g several; tc, tg translucent; 32 / p colours
 * from the texture or from a palette; g: textures that stop at their sides or are mirrored. */
    .syntax unified
    .arch armv7-a
    .arch_extension mp
    .fpu neon-vfpv4
    .arm
    .text
#define RC_EDGE 0
#define RC_COLOR 8
#define RC_CUT 16
#define RC_FLAGS 20
#define RC_PITCH 24
#define RC_EMARK 28
#define RC_INV 32
#define RC_DIV 36
#define RC_LE 40
#define RC_PIDW 44
#define RC_DATA 48
#define RC_MODE 56
#define RC_WB 60
#define RC_PA 64
#define RC_AREF 72
#define RC_PID 80
#define RC_FOG8 88
#define RC_LANE 96
#define RC_WM1 104
#define RC_FOGW 108
#define RC_IDK 112
#define RC_PA31 116
#define RC_COL 120
#define RC_ARW 124
#define RC_REC 132
#define RC_KFROM 136
#define RC_N 144
#define RC_DP 148
#define RC_B0 152

/* The next row that has something: its depth test, and the step t along it: t(k) = A k + B k^2 (f3d_v8.h says why).
 * r12 struct f3d_rc. Gives r0 the groups, r1 r2 colours and depths of the first one, r3 how many * 4 (0: no more rows), r6 the edge.
 * r4, r5 and q4-q7 are kept */
    .p2align 4
.Lrk:
    .word 0, 1, 2, 3
    .word 0, 1, 4, 9
    .word 16, 24, 32, 40
.Lrh:
    .float 0.5, 1.0
.Lrt:
    .word 0xffffffff, 0xffffffff, 0xff, 0, 0xffff, 0, 0xffffff, 0, 0xffffffff, 0, 0xffffffff, 0xff, 0xffffffff, 0xffff, 0xffffffff, 0xffffff
    .p2align 4
f3d_rowset:
    push        {r12, lr}
1:  ldrd        r6, r7, [r12, #RC_EDGE]
    ldrd        r0, r1, [r12, #RC_COLOR]
    subs        r9, r7, #1
    ldr         r3, [r12, #RC_PITCH]
    blt         9f
    add         r8, r6, #4
    ldr         lr, [r12, #RC_CUT]
    strd        r8, r9, [r12, #RC_EDGE]
    mov         r2, r1
    ldr         r7, [r6, #1408]
    add         r10, r0, r3
    ldr         r8, [r6, #1584]
    add         r11, r1, r3
    strd        r10, r11, [r12, #RC_COLOR]
    uxth        r7, r7
    cmp         r9, #2
    ldr         r9, [r6, #1416]
    mov         r1, r0
    uxth        r9, r9
    movlo       r9, r7
    add         r10, r10, r3            /* the beginning of two rows further down, asked for now */
    add         r11, r11, r3
    pld         [r11, r9, lsl #2]
    add         r11, r11, #64
    pldw        [r10, r9, lsl #2]
    pld         [r11, r9, lsl #2]
    uxth        r8, r8
    cmp         lr, #0
    mov         r10, #0
    mov         r11, r8
    beq         2f
    ldrh        r10, [lr]               /* hidden.h: where what can be seen begins and ends */
    ldrh        r3, [lr, #64]
    add         lr, lr, #2
    str         lr, [r12, #RC_CUT]
    cmp         r3, r8
    movlo       r11, r3
    cmp         r10, r11
    bhs         1b
2:  cmp         r8, #0
    beq         1b
    ldr         r0, [r6]                /* w0, dw */
    add         r1, r1, r7, lsl #2
    ldr         r3, [r6, #0xb0]
    add         r2, r2, r7, lsl #2
    vldr        s0, [r6]
    vldr        s1, [r6, #0xb0]
    cmp         r3, #0
    mov         r7, r3
    rsblt       r7, r3, #0
    addlt       r0, r0, r3
    vcvt.f32.s32 d0, d0
    umull       r9, lr, r7, r8
    vldr        d1, .Lrh
    cmp         lr, #0
    bne         7f
    cmp         r9, r0
    vfma.f32    s0, s1, s2              /* the middle of w along the row */
    bhi         7f
    cmp         r8, #5
    ldr         r0, [r12, #RC_INV]
    blo         7f
    vdiv.f32    s7, s1, s0
    add         r0, r0, r8, lsl #2
    sub         r9, r11, r10
    adr         lr, .Lrk
    add         r9, r9, #7
    ldr         r7, [r12, #RC_REC]
    vldr        s6, [r0]                /* 1 / n */
    lsr         r9, r9, #3
    add         r0, r2, r10, lsl #2
    vsub.f32    s4, s3, s7
    vmul.f32    s5, s7, s6
    vmul.f32    s4, s4, s6
    vmul.f32    s5, s5, s6
    vld1.32     {d16-d19}, [lr :128]!
    vld1.32     {d20-d21}, [lr :128]
    vcvt.s32.f32 d2, d2, #30
    cmp         r10, #0
    add         lr, r6, #0xb0
    vdup.32     q11, d2[0]
    vdup.32     q2, d2[1]
    vmul.i32    q0, q8, q11
    vmul.i32    q1, q10, q2
    vshl.i32    q11, q11, #2
    vmla.i32    q0, q9, q2
    vadd.i32    q1, q1, q11
    vshl.i32    q2, q2, #5
    bne         6f
3:  vld1.32     {d6[], d7[]}, [r6]
    vld1.32     {d16[], d17[]}, [lr]
    add         lr, r12, #RC_PIDW
    ldr         r3, [r12, #RC_LE]
    vld1.32     {d18[], d19[]}, [lr]
    cmp         r3, #0
    bne         5f
.macro ROWA cmp
4:  vshrn.i32   d20, q0, #15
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
    subs        r9, r9, #1
    vadd.i32    q13, q13, q3
    \cmp        q14, q14, q12
    vorr        q12, q12, q9
    \cmp        q15, q15, q13
    vorr        q13, q13, q9
    vmovn.i32   d22, q14
    vmovn.i32   d23, q15
    vmovn.i16   d22, q11
    vmov.i32    d23, #0
    vst1.64     {d20-d23}, [r7 :64]!
    vst1.64     {d24-d27}, [r7 :64]!
    bgt         4b
.endm
    ROWA        vcgt.u32
8:  and         r9, r11, #7             /* past the end of the row: never drawn */
    adr         lr, .Lrt
    ldr         r0, [r12, #RC_REC]
    add         lr, lr, r9, lsl #3
    vldr        d1, [r7, #-48]
    vldr        d0, [lr]
    strd        r10, r11, [r12, #RC_KFROM]
    sub         r3, r7, r0
    vand        d0, d0, d1
    add         r1, r1, r10, lsl #2
    add         r2, r2, r10, lsl #2
    str         r8, [r12, #RC_N]
    lsr         r3, r3, #4
    str         r2, [r12, #RC_DP]
    vstr        d0, [r7, #-48]
    pop         {r12, pc}
5:  ROWA        vcge.u32
    b           8b
6:  lsr         r3, r10, #2             /* m steps of 4 pixels further on, the same as adding m times */
    sub         r8, r3, #1
    mul         r8, r8, r3
    vdup.32     q8, r3
    lsr         r8, r8, #1
    vmla.i32    q0, q1, q8
    vdup.32     q9, r8
    ldr         r8, [r6, #1584]
    vmla.i32    q0, q2, q9
    vmla.i32    q1, q2, q8
    uxth        r8, r8
    b           3b
/* the few rows where w changes so much (or so short) that the step is a division (f3d_rowa_div) */
7:  push        {r1, r2}
    sub         sp, sp, #24
    ldr         r9, [r12, #RC_PIDW]
    strd        r10, r11, [sp, #4]
    str         r8, [sp]
    ldr         lr, [r12, #RC_LE]
    str         r9, [sp, #12]
    ldr         r0, [r12, #RC_REC]
    str         lr, [sp, #16]
    add         r1, r2, r10, lsl #2
    ldr         r7, [r12, #RC_DIV]
    ldr         r2, [r6]
    ldr         r3, [r6, #0xb0]
    blx         r7
    add         sp, sp, #24
    pop         {r1, r2}
    ldr         r12, [sp]
    sub         r9, r11, r10
    add         r9, r9, #7
    ldr         r7, [r12, #RC_REC]
    bic         r9, r9, #7
    add         r7, r7, r9, lsl #3
    b           8b
9:  mov         r3, #0
    pop         {r12, pc}

/* edge marking: the first lo and the last hi pixels of the row get 0x40 as the top byte, where they were drawn (r12: struct f3d_rc) */
    .p2align 4
f3d_rowmark:
    ldr         r6, [r12, #RC_EDGE]
    ldr         r7, [r6, #1756]
    ldrd        r8, r9, [r12, #RC_KFROM]
    ldrd        r10, r11, [r12, #RC_N]  /* n, depths */
    ldr         r0, [r12, #RC_REC]
    uxth        r6, r7                  /* lo */
    lsr         r7, r7, #16             /* hi */
    cmp         r6, r9
    movhi       r6, r9
    subs        r7, r10, r7
    movlo       r7, r10                 /* where the last ones begin */
    sub         r6, r6, r8              /* from here counted from the first group */
    subs        r7, r7, r8
    movlt       r7, #0
    sub         r9, r9, r8
    mov         r1, #0
1:  cmp         r1, r6
    bge         3f
2:  bic         r2, r1, #7
    and         r3, r1, #7
    add         r2, r0, r2, lsl #3
    add         r2, r2, r3
    ldrb        r2, [r2, #24]
    cmp         r2, #0
    ldrne       r3, [r11, r1, lsl #2]
    orrne       r3, r3, #0x40000000
    strne       r3, [r11, r1, lsl #2]
    add         r1, r1, #1
    b           1b
3:  cmp         r7, r9
    bxhs        lr
    mov         r1, r7
    mov         r6, r9
    mov         r7, r9
    b           1b

/* the texels of 8 pixels (d16-d19, FETCH1 and FETCH2), out of t (r0), U0 (q2), V0 (q3), the steps and the width (d2), the sides (q4, q5), the texture (r4)
   and its palette (r5); d21: what passed the depth test */
.macro FETCH1 gen
vld1.16     {d0, d1}, [r0 :64]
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
.endm
/* (apart: what comes out of NEON takes a while, so there is other work in between where there is any) */
.macro FETCH2 pal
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
.endm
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

.macro RUN name alpha kind pal gen
    .global \name
    .hidden \name
    .type \name, %function
    .p2align 4
\name:
    push        {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    vpush       {d8-d15}
    push        {r0}                    /* (the stack is a multiple of 8 here) */
    mov         r12, r0
    add         lr, r0, #RC_WM1
    vld1.16     {d8[], d9[]}, [lr]!
    vld1.16     {d10[], d11[]}, [lr]!
  .if \kind == 0
    vld1.32     {d12[], d13[]}, [lr]
  .elseif \kind == 1
    add         lr, r0, #RC_COL
    vld1.8      {d12[]}, [lr]!
    vld1.8      {d13[]}, [lr]!
    vld1.8      {d14[]}, [lr]
  .endif
    ldrd        r4, r5, [r0, #RC_DATA]
30: bl          f3d_rowset
    cmp         r3, #0
    beq         40f
1:  ldrd        r8, r9, [r0, #16]
    orrs        lr, r8, r9
    bne         2f
    sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    add         r1, r1, #32
    add         r2, r2, #32
    bge         1b
    b           30b
2:  vldr        d2, [r12, #RC_LANE]     /* - tw */
    vldr        s0, [r6, #704]          /* u v */
    vldr        s4, [r6, #880]          /* their steps */
    vshll.s16   q8, d0, #15
    vcgt.s16    d1, d2, #0
    vshll.s16   q9, d1, #10
    vsub.i32    q8, q8, q9              /* + 0x400 where the step is above 0 */
  .if \kind == 2
    add         r7, r6, #1056
    vldr        s6, [r7, #176]
    vldr        s7, [r7, #528]
    vldr        s0, [r7]
    vldr        s1, [r7, #352]
    vdup.16     q6, d0[0]
    vdup.16     q7, d0[1]
  .if \alpha
    vdup.16     d24, d0[3]
    vstr        d24, [r12, #RC_B0]
  .else
    vdup.16     q12, d0[3]
  .endif
  .endif
    vdup.32     q2, d16[0]
    vdup.32     q3, d16[1]
  .if \alpha
    vmov.i8     d31, #31
  .elseif \kind
    vldr        d30, [r12, #RC_FOG8]
    vldr        d31, [r12, #RC_AREF]
  .else
    add         lr, r12, #RC_ARW
    vld1.32     {d30[], d31[]}, [lr]
  .endif
    b           4f
    .p2align 4
3:  ldrd        r6, r7, [r0, #16]
    orrs        r12, r6, r7
    beq         8f
  .if \alpha
4:  FETCH1      \gen
  .if \kind == 2
    ldr         r12, [sp]
    vldr        d24, [r12, #RC_B0]
    vmov        d25, d24
    vqdmulh.s16 q13, q0, d3[0]
    vqdmulh.s16 q14, q0, d3[1]
    vqdmulh.s16 q0, q0, d3[3]
    vadd.i16    q13, q13, q6
    vadd.i16    q14, q14, q7
    vadd.i16    q0, q0, q12
    vshrn.i16   d26, q13, #3
    vshrn.i16   d27, q14, #3
    vshrn.i16   d28, q0, #3
  .endif
    FETCH2      \pal
    ldr         r12, [sp]
    vuzp.8      q8, q9
    vldr        d22, [r12, #RC_PA]
    vuzp.8      d16, d17
    vldr        d23, [r12, #RC_AREF]
    vuzp.8      d18, d19
    vaddl.u8    q12, d22, d19
    vmlal.u8    q12, d22, d19
    vshrn.i16   d19, q12, #5            /* its alpha, with the polygon's */
    vcgt.u8     d20, d19, d23
    vceq.i8     d22, d19, d31           /* opaque */
    vand        d20, d20, d21
    vmov        r6, r7, d20
    orrs        r8, r6, r7
    beq         8f
  .if \kind == 2
    vaddl.u8    q0, d26, d16
    vaddl.u8    q12, d27, d18
    vmlal.u8    q0, d26, d16
    vmlal.u8    q12, d27, d18
    vaddl.u8    q15, d28, d17
    vshrn.i16   d16, q0, #6
    vmlal.u8    q15, d28, d17
    vshrn.i16   d18, q12, #6
    vshrn.i16   d17, q15, #6
    vmov.i8     d31, #31
  .else
    vaddl.u8    q0, d12, d16
    vaddl.u8    q12, d13, d18
    vmlal.u8    q0, d12, d16
    vmlal.u8    q12, d13, d18
    vaddl.u8    q13, d14, d17
    vshrn.i16   d16, q0, #6
    vmlal.u8    q13, d14, d17
    vshrn.i16   d18, q12, #6
    vshrn.i16   d17, q13, #6
  .endif
    ldrd        r8, r9, [r12, #RC_IDK]  /* r9: the polygon's alpha is 31, so its pixels can be opaque */
    vldr        d21, [r12, #RC_FOG8]
    orr         r3, r3, #1
    cmp         r9, #0
    beq         5f
    vand        d23, d20, d22
    vmov        r6, r7, d23
    and         r6, r6, r7
    cmn         r6, #1
    bne         5f
    vorr        d19, d19, d21           /* all opaque: stored as they are */
    vmov        d21, d17
    vmov        d17, d18
    vmov        d18, d21
    add         r12, r0, #32
    vst4.8      {d16, d17, d18, d19}, [r1]!
    vld1.64     {d24-d27}, [r12 :64]
    vst1.32     {d24-d27}, [r2]!
    b           6f
5:  add         r8, r8, r1, lsr #2      /* their ids */
    vld4.8      {d24, d25, d26, d27}, [r1]
    vand        d23, d27, d31
    vceq.i8     d28, d23, #0            /* nothing translucent there yet: the colour goes whole */
    vsub.i8     d30, d31, d19
    vand        d29, d28, d31
    vbic        d30, d30, d28
    vorr        d29, d29, d19
    vmov.i8     d28, #1
    vmax.u8     d23, d23, d19
    vadd.i8     d29, d29, d28
    vmull.u8    q0, d16, d29
    vmlal.u8    q0, d24, d30
    vshrn.i16   d16, q0, #5
    vmull.u8    q0, d18, d29
    vmlal.u8    q0, d25, d30
    vshrn.i16   d18, q0, #5
    vmull.u8    q0, d17, d29
    vmlal.u8    q0, d26, d30
    vld1.8      {d30}, [r8]
    vshrn.i16   d17, q0, #5
    vldr        d0, [r12, #RC_PID]
    vceq.i8     d28, d30, d0
    vorr        d29, d27, d22
    vbic        d28, d28, d22
    vand        d29, d29, d21
    vbic        d20, d20, d28           /* the same translucent polygon is there already: not again */
    vorr        d23, d23, d29
    vbit        d24, d16, d20
    vbit        d25, d18, d20
    vbit        d26, d17, d20
    vbit        d27, d23, d20
    vbic        d29, d20, d22
    vst4.8      {d24, d25, d26, d27}, [r1]!
    vbit        d30, d0, d29
    vst1.8      {d30}, [r8]
    cmp         r9, #0
    addeq       r2, r2, #32
    beq         6f
    vand        d20, d20, d22
    add         r12, r0, #32
    vmovl.s8    q10, d20
    vld1.64     {d16-d19}, [r12 :64]
    vmovl.s16   q11, d21
    vmovl.s16   q10, d20
    vld1.32     {d24-d27}, [r2]
    vbit        q12, q8, q10
    vbit        q13, q9, q11
    vst1.32     {d24-d27}, [r2]!
6:  sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    bge         3b
    b           20f
8:  sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    add         r1, r1, #32
    add         r2, r2, #32
    bge         3b
    b           20f
  .else
4:  FETCH1      \gen
  .if \kind == 2
    vqdmulh.s16 q11, q0, d3[0]
    vqdmulh.s16 q13, q0, d3[1]
    vqdmulh.s16 q14, q0, d3[3]
    vadd.i16    q11, q11, q6
    vadd.i16    q13, q13, q7
    vadd.i16    q14, q14, q12
    vshrn.i16   d0, q11, #3
    vshrn.i16   d1, q13, #3
    vshrn.i16   d26, q14, #3
  .endif
    FETCH2      \pal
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
    SHADE       d0, d1, d26
  .elseif \kind == 1
    SHADE       d12, d13, d14
  .endif
    and         r8, r6, r7
    cmn         r8, #1
    bne         7f
    add         r12, r0, #32
    orr         r3, r3, #1
    vld1.64     {d20-d23}, [r12 :64]
    vst1.32     {d16-d19}, [r1]!
    vst1.32     {d20-d23}, [r2]!
6:  sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    bge         3b
    b           20f
8:  sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    add         r1, r1, #32
    add         r2, r2, #32
    bge         3b
    b           20f
7:  vldr        d20, [r0, #24]          /* only a part of them */
    vldr        d21, [r0, #16]
    vbic        d21, d21, d20
    orrs        r8, r6, r7
    vmov        r6, r7, d21
    orreq       r3, r3, #2
    beq         8b
    orrs        r6, r6, r7
    orr         r3, r3, #1
    orrne       r3, r3, #2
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
  .endif
    .p2align 2
20: ldr         r12, [sp]
    ldr         lr, [r12, #RC_FLAGS]
    ldr         r6, [r12, #RC_EMARK]
    orr         lr, lr, r3
    and         r3, r3, #1
    str         lr, [r12, #RC_FLAGS]
    tst         r3, r6
    beq         30b
    bl          f3d_rowmark
    b           30b
40: add         sp, sp, #4
    vpop        {d8-d15}
    pop         {r4, r5, r6, r7, r8, r9, r10, r11, pc}
    .size \name, .-\name
.endm
    RUN f3d_run_w32, 0, 0, 0, 0
    RUN f3d_run_wp, 0, 0, 1, 0
    RUN f3d_run_w32g, 0, 0, 0, 1
    RUN f3d_run_wpg, 0, 0, 1, 1
    RUN f3d_run_c32, 0, 1, 0, 0
    RUN f3d_run_cp, 0, 1, 1, 0
    RUN f3d_run_c32g, 0, 1, 0, 1
    RUN f3d_run_cpg, 0, 1, 1, 1
    RUN f3d_run_g32, 0, 2, 0, 0
    RUN f3d_run_gp, 0, 2, 1, 0
    RUN f3d_run_g32g, 0, 2, 0, 1
    RUN f3d_run_gpg, 0, 2, 1, 1
    RUN f3d_run_tc32, 1, 1, 0, 0
    RUN f3d_run_tcp, 1, 1, 1, 0
    RUN f3d_run_tc32g, 1, 1, 0, 1
    RUN f3d_run_tcpg, 1, 1, 1, 1
    RUN f3d_run_tg32, 1, 2, 0, 0
    RUN f3d_run_tgp, 1, 2, 1, 0
    RUN f3d_run_tg32g, 1, 2, 0, 1
    RUN f3d_run_tgpg, 1, 2, 1, 1
    .section .note.GNU-stack,"",%progbits
