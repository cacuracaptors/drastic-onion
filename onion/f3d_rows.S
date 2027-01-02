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
#define RC_SET 128
#define RC_REC 132
#define RC_OUT 136
#define RC_B0 152
#define RC_FLAT 168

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
    .p2align 4
    .global f3d_rowset
    .hidden f3d_rowset
f3d_rowset:
    push        {r12, lr}
1:  ldrd        r6, r7, [r12, #RC_EDGE]
    vldr        d1, .Lrh                /* 0.5, 1 */
    subs        r9, r7, #1
    blt         9f
    vldr        s0, [r6]                /* w0, dw */
    add         r8, r6, #4
    vldr        s1, [r6, #0xb0]
    ldrd        r0, r1, [r12, #RC_COLOR]
    vcvt.f32.s32 d0, d0
    strd        r8, r9, [r12, #RC_EDGE]
    ldr         r3, [r12, #RC_PITCH]
    ldr         lr, [r12, #RC_CUT]
    vmov.f32    s6, s0
    mov         r2, r1
    vfma.f32    s6, s1, s2              /* the middle of w along the row */
    ldr         r7, [r6, #1408]
    add         r10, r0, r3
    ldr         r8, [r6, #1584]
    add         r11, r1, r3
    vdiv.f32    s7, s1, s6              /* (16 cycles; what follows does not wait for it) */
    strd        r10, r11, [r12, #RC_COLOR]
    uxth        r7, r7
    cmp         r9, #2
    ldr         r9, [r6, #1416]
    mov         r1, r0
    uxth        r8, r8
    uxth        r9, r9
    movlo       r9, r7
    add         r10, r10, r3            /* the beginning of two rows further down, asked for now */
    add         r11, r11, r3
    add         r1, r1, r7, lsl #2
    pld         [r11, r9, lsl #2]
    add         r11, r11, #64
    pldw        [r10, r9, lsl #2]
    add         r2, r2, r7, lsl #2
    pld         [r11, r9, lsl #2]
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
2:  cmp         r8, #5
    ldr         r0, [r6]
    ldr         r3, [r6, #0xb0]
    blo         10f
    cmp         r3, #0
    mov         r7, r3
    rsblt       r7, r3, #0
    addlt       r0, r0, r3
    umull       r9, lr, r7, r8
    cmp         lr, #0
    bne         7f
    cmp         r9, r0
    bhi         7f
    ldr         r0, [r12, #RC_INV]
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
    vld1.32     {d18[]}, [lr]
    vmov        d19, d18
    vmov.i32    d23, #0xff000000
    vorr        q3, q3, q9              /* the id of the polygon goes along with w, and takes the place of the top byte of what is there */
    cmp         r3, #0
    bne         5f
.macro ROWA cmp cub=0
4:  vshrn.i32   d20, q0, #15
    pld         [r0, #128]
    vadd.i32    q0, q0, q1
    vld1.32     {d28-d31}, [r0]!
    vadd.i32    q1, q1, q2
  .if \cub
    vadd.i32    d4, d4, d19
    vadd.i32    d5, d5, d19
  .endif
    vshll.i16   q12, d20, #16
    vshrn.i32   d21, q0, #15
    vadd.i32    q0, q0, q1
    vadd.i32    q1, q1, q2
  .if \cub
    vadd.i32    d4, d4, d19
    vadd.i32    d5, d5, d19
  .endif
    vbit        d28, d18, d23
    vqdmulh.s32 q12, q12, q8
    vbit        d29, d18, d23
    vshll.i16   q13, d21, #16
    vbit        d30, d18, d23
    vqdmulh.s32 q13, q13, q8
    vbit        d31, d18, d23
    vadd.i32    q12, q12, q3
    subs        r9, r9, #1
    vadd.i32    q13, q13, q3
    \cmp        q14, q14, q12
    \cmp        q15, q15, q13
    vmovn.i32   d28, q14
    vmovn.i32   d29, q15
    vmovn.i16   d22, q14
    vst1.64     {d20-d22}, [r7 :64]
    add         r7, r7, #32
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
    sub         r3, r7, r0
    vand        d0, d0, d1
    add         r1, r1, r10, lsl #2
    add         r2, r2, r10, lsl #2
    lsr         r3, r3, #4
    ldr         lr, [r12, #RC_EMARK]
    vstr        d0, [r7, #-48]
    cmp         lr, #0
    popeq       {r12, pc}
    /* edge marking: the first lo and the last hi pixels of the row get 0x40 as the top byte */
    ldr         r7, [r6, #1760]
    sub         lr, r11, r10            /* (all counted from the first group: where the row ends) */
    uxth        r9, r7                  /* lo */
    subs        r7, r8, r7, lsr #16
    movlo       r7, r8
    sub         r9, r9, r10
    subs        r7, r7, r10             /* where the last ones begin */
    movlt       r7, #0
    cmp         r9, lr
    movgt       r9, lr
    mov         r8, #0
    cmp         r9, #0
    ble         13f
12: bic         r10, r8, #7
    add         r10, r10, r8
    add         r8, r8, #1
    add         r10, r0, r10, lsl #2
    ldr         r11, [r10, #32]
    cmp         r8, r9
    orr         r11, r11, #0x40000000
    str         r11, [r10, #32]
    blt         12b
13: cmp         r7, lr
    bge         15f
14: bic         r10, r7, #7
    add         r10, r10, r7
    add         r7, r7, #1
    add         r10, r0, r10, lsl #2
    ldr         r11, [r10, #32]
    cmp         r7, lr
    orr         r11, r11, #0x40000000
    str         r11, [r10, #32]
    blt         14b
15: pop         {r12, pc}
5:  cmp         r3, #2
    beq         16f
    bhi         50f
    ROWA        vcge.u32
    b           8b
    .p2align 4
.Lrf:
    .float 0.0, 1.0, 2.0, 3.0
.Lrt:
    .word 0xffffffff, 0xffffffff, 0xff, 0, 0xffff, 0, 0xffffff, 0, 0xffffffff, 0, 0xffffffff, 0xff, 0xffffffff, 0xffff, 0xffffffff, 0xffffff
/* shadows with id 0 only mark (bit 31) the depths where they fail the test: nothing for the second pass (f3d_run_mark). q4-q6 are its own */
.macro MARKG tail
    vshrn.i32   d20, q0, #15
    vadd.i32    q0, q0, q1
    vld1.32     {d28-d31}, [r0]
    vadd.i32    q1, q1, q2
    vshll.i16   q12, d20, #16
    vshrn.i32   d21, q0, #15
    vadd.i32    q0, q0, q1
    vadd.i32    q1, q1, q2
    vqdmulh.s32 q12, q12, q8
    vshll.i16   q13, d21, #16
    vand        q10, q14, q9
    vqdmulh.s32 q13, q13, q8
    vand        q11, q15, q9
    vadd.i32    q12, q12, q3
    vadd.i32    q13, q13, q3
    vcgt.u32    q10, q10, q12
    vcgt.u32    q11, q11, q13
  .if \tail
    vorr        q10, q10, q5
    vorr        q11, q11, q6
  .endif
    vbic        q10, q4, q10
    vbic        q11, q4, q11
    vorr        q14, q14, q10
    vorr        q15, q15, q11
    vst1.32     {d28-d31}, [r0]!
.endm
16: and         r3, r11, #7
    adr         lr, .Lrt
    add         lr, lr, r3, lsl #3
    vmov.i32    q9, #0x00ffffff
    vldr        d12, [lr]
    vmov.i32    q4, #0x80000000
    vmvn        d12, d12
    vmovl.s8    q11, d12
    vmovl.s16   q5, d22
    vmovl.s16   q6, d23
17: subs        r9, r9, #1
    pld         [r0, #128]
    ble         18f
    MARKG       0
    b           17b
18: MARKG       1
    b           1b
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
/* 1 to 4 pixels: one pixel has t = 0; the others by a division, as in f3d_v8.h */
10: cmp         r8, #1
    blo         1b
    ldr         r7, [r12, #RC_REC]
    mov         r9, #1
    beq         11f
    add         r0, r0, r3
    vmov        s5, r8
    vmov        s4, r0
    adr         lr, .Lrf
    vcvt.f32.s32 d2, d2
    vld1.32     {d16, d17}, [lr :128]   /* 0 1 2 3 */
    vmul.f32    s4, s4, s5
    vmul.f32    q9, q8, d0[0]           /* k w0 */
    vdup.32     q10, d2[0]
    vmls.f32    q10, q8, d0[1]          /* w1 n - k dw */
    vrecpe.f32  q11, q10
    vrecps.f32  q12, q11, q10
    vmul.f32    q11, q11, q12
    vrecps.f32  q12, q11, q10
    vmul.f32    q11, q11, q12
    vmul.f32    q9, q9, q11
    vcvt.s32.f32 q0, q9, #15
    vshl.i32    q0, q0, #15
    mov         r0, r2
    add         lr, r6, #0xb0
    b           3b
11: vmov.i32    q0, #0
    mov         r0, r2
    add         lr, r6, #0xb0
    b           3b
/* the few rows where w changes so much (or so short) that the step is a division (f3d_rowa_div) */
7:  ldr         lr, [r12, #RC_LE]
    cmp         lr, #2
    bne         70f
    push        {r1, r2}                /* (marks of shadows: in C) */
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
/* where w changes up to a quarter (an eighth in long rows): the cubic of f3d_v8.h, the same operations in the same order. s7: dw / (w in the middle) */
70:
#ifdef F3D_NO_CUBIC
    b           30f                     /* (to compare: a division in all of them) */
#endif
    cmp         r8, #8
    lsl         lr, r7, #2
    bls         30f
    cmp         r8, #64
    addhi       lr, r7, r7, lsl #2
    cmp         r8, #128
    lslhi       lr, r7, #3
    cmp         lr, r0
    bhi         30f
    cmp         r8, #256
    ldr         r0, [r12, #RC_INV]
    bhi         79f
    adr         lr, .Lrq
    vldr        s10, .Lrq + 96
    vmul.f32    s9, s7, s7
    add         r0, r0, r8, lsl #2
    vldm        lr, {d16-d27}           /* 0...7, their squares and cubes */
    vldr        s8, [r0]                /* 1 / n */
    vmov.f32    s11, s7
    vmul.f32    s9, s9, s10
    vldr        s10, .Lrq + 100
    vmul.f32    s14, s8, s8
    vfma.f32    s11, s7, s9             /* G */
    vldr        s6, .Lrq + 104
    vmov.f32    s13, s11
    vmul.f32    s12, s11, s7            /* b */
    vfms.f32    s13, s12, s2            /* a */
    vmul.f32    s4, s12, s8
    vsub.f32    s0, s3, s13
    vsub.f32    s1, s13, s12
    vmul.f32    s4, s4, s14             /* C */
    vmul.f32    s0, s0, s8              /* A */
    vmul.f32    s1, s1, s14             /* B */
    vmul.f32    s5, s4, s10             /* 96 C */
    vmov.f32    s12, #4.0
    vmul.f32    s15, s1, s6
    vmul.f32    s6, s5, s12             /* 384 C: the third difference */
    vmul.f32    q14, q8, d0[0]
    vfma.f32    s15, s5, s12            /* 32 B + 384 C: the second one, at 0 */
    vmul.f32    q15, q9, d0[0]
    vmla.f32    q14, q10, d0[1]
    vmla.f32    q15, q11, d0[1]
    vdup.32     q11, d7[1]
    vmla.f32    q14, q12, d2[0]
    vmla.f32    q15, q13, d2[0]
    vmla.f32    q11, q8, d2[1]
    vdup.32     q12, d3[0]
    vcvt.s32.f32 q0, q14, #30           /* t, its first and second differences, in steps of 4 */
    vcvt.s32.f32 q1, q15, #30
    vcvt.s32.f32 q2, q11, #30
    vcvt.s32.f32 q12, q12, #30
    cmp         r10, #0
    vsub.i32    q1, q1, q0
    beq         71f
    lsr         r3, r10, #2             /* m steps further on, the same as adding m times */
    movw        r0, #0xaaab
    sub         r9, r3, #1
    movt        r0, #0xaaaa             /* (1 / 3 of a multiple of 3) */
    mul         r9, r9, r3
    sub         r7, r3, #2
    lsr         r9, r9, #1
    mul         r7, r7, r9
    vdup.32     q13, r3
    mul         r7, r7, r0
    vdup.32     q14, r9
    vmla.i32    q0, q1, q13
    vdup.32     q15, r7
    vmla.i32    q0, q2, q14
    vmla.i32    q1, q2, q13
    vmla.i32    q0, q12, q15
    vmla.i32    q1, q12, q14
    vmla.i32    q2, q12, q13
71: add         lr, r6, #0xb0
    vld1.32     {d6[], d7[]}, [r6]
    sub         r9, r11, r10
    vld1.32     {d16[], d17[]}, [lr]
    add         lr, r12, #RC_PIDW
    ldr         r3, [r12, #RC_LE]
    add         r9, r9, #7
    vld1.32     {d18[]}, [lr]
    ldr         r7, [r12, #RC_REC]
    add         r0, r2, r10, lsl #2
    vmov        d19, d24
    lsr         r9, r9, #3
    vmov.i32    d23, #0xff000000
    vorr        d6, d6, d18
    vorr        d7, d7, d18
    cmp         r3, #0
    beq         73f
    cmp         r3, #3
    beq         51f
    b           72f
73:
    ROWA        vcgt.u32, 1
    b           8b
72: ROWA        vcge.u32, 1
    b           8b
    .p2align 4
.Lrq:
    .float 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0
    .float 0.0, 1.0, 4.0, 9.0, 16.0, 25.0, 36.0, 49.0
    .float 0.0, 1.0, 8.0, 27.0, 64.0, 125.0, 216.0, 343.0
    .float 0.0429, 96.0, 32.0, 0.0
/* rows of more than 256 pixels (f3d_cubic8): steps of 8 pixels, in q0 q1, q2 q4, q5 q6 and q7 */
79: ldr         lr, [r12, #RC_LE]
    cmp         lr, #3
    beq         90f
80: vpush       {d8-d15}
    adr         lr, .Lrq8
    vldr        s10, .Lrq8
    add         r0, r0, r8, lsl #2
    vldr        s8, [r0]                /* 1 / n */
    vmul.f32    s9, s7, s7
    vmov.f32    s11, s7
    vldr        s6, .Lrq8 + 4           /* 384 */
    vldr        s15, .Lrq8 + 8          /* 128 */
    vmul.f32    s9, s9, s10
    vmov.f32    s10, #8.0
    vmul.f32    s14, s8, s8
    vfma.f32    s11, s7, s9             /* G */
    add         lr, lr, #16
    vmov.f32    s13, s11
    vmul.f32    s12, s11, s7            /* b */
    vfms.f32    s13, s12, s2            /* a */
    vmul.f32    s4, s12, s8
    vsub.f32    s0, s3, s13
    vsub.f32    s1, s13, s12
    vmul.f32    s4, s4, s14             /* C */
    vmul.f32    s0, s0, s8              /* A */
    vmul.f32    s1, s1, s14             /* B */
    vmul.f32    s5, s4, s6              /* 384 C */
    vmul.f32    s7, s5, s10             /* 3072 C: the third difference */
    vmul.f32    s6, s1, s15
    vfma.f32    s6, s5, s10             /* 128 B + 3072 C: the second one, at 0 */
    vld1.32     {d16-d19}, [lr]!        /* q8 0...3, q9 4...7 */
    vdup.32     q5, d3[0]
    vdup.32     q6, d3[0]
    vdup.32     q7, d3[1]
    vmla.f32    q5, q8, d2[1]
    vmla.f32    q6, q9, d2[1]
    vcvt.s32.f32 q7, q7, #30
    vcvt.s32.f32 q5, q5, #30
    vcvt.s32.f32 q6, q6, #30
    vld1.32     {d20-d23}, [lr]!        /* 8...15 */
    vmul.f32    q12, q8, d0[0]
    vmul.f32    q13, q9, d0[0]
    vmul.f32    q14, q10, d0[0]
    vmul.f32    q15, q11, d0[0]
    vld1.32     {d16-d19}, [lr]!        /* their squares */
    vld1.32     {d20-d23}, [lr]!
    vmla.f32    q12, q8, d0[1]
    vmla.f32    q13, q9, d0[1]
    vmla.f32    q14, q10, d0[1]
    vmla.f32    q15, q11, d0[1]
    vld1.32     {d16-d19}, [lr]!        /* and cubes */
    vld1.32     {d20-d23}, [lr]!
    vmla.f32    q12, q8, d2[0]
    vmla.f32    q13, q9, d2[0]
    vmla.f32    q14, q10, d2[0]
    vmla.f32    q15, q11, d2[0]
    vcvt.s32.f32 q0, q12, #30
    vcvt.s32.f32 q1, q13, #30
    vcvt.s32.f32 q2, q14, #30
    vcvt.s32.f32 q4, q15, #30
    cmp         r10, #0
    vsub.i32    q2, q2, q0
    vsub.i32    q4, q4, q1
    beq         81f
    lsr         r3, r10, #3
    movw        r0, #0xaaab
    sub         r9, r3, #1
    movt        r0, #0xaaaa             /* (1 / 3 of a multiple of 3) */
    mul         r9, r9, r3
    sub         r7, r3, #2
    lsr         r9, r9, #1
    mul         r7, r7, r9
    vdup.32     q13, r3
    mul         r7, r7, r0
    vdup.32     q14, r9
    vdup.32     q15, r7
    vmla.i32    q0, q2, q13
    vmla.i32    q1, q4, q13
    vmla.i32    q0, q5, q14
    vmla.i32    q1, q6, q14
    vmla.i32    q0, q7, q15
    vmla.i32    q1, q7, q15
    vmla.i32    q2, q5, q13
    vmla.i32    q4, q6, q13
    vmla.i32    q2, q7, q14
    vmla.i32    q4, q7, q14
    vmla.i32    q5, q7, q13
    vmla.i32    q6, q7, q13
81: add         lr, r6, #0xb0
    vld1.32     {d6[], d7[]}, [r6]
    sub         r9, r11, r10
    vld1.32     {d16[], d17[]}, [lr]
    add         lr, r12, #RC_PIDW
    ldr         r3, [r12, #RC_LE]
    add         r9, r9, #7
    vld1.32     {d18[]}, [lr]
    ldr         r7, [r12, #RC_REC]
    add         r0, r2, r10, lsl #2
    lsr         r9, r9, #3
    vmov.i32    d23, #0xff000000
    vorr        d6, d6, d18
    vorr        d7, d7, d18
    cmp         r3, #0
    bne         82f
.macro ROWL cmp
4:  vshrn.i32   d20, q0, #15
    vshrn.i32   d21, q1, #15
    pld         [r0, #128]
    vadd.i32    q0, q0, q2
    vld1.32     {d28-d31}, [r0]!
    vadd.i32    q1, q1, q4
    vshll.i16   q12, d20, #16
    vadd.i32    q2, q2, q5
    vshll.i16   q13, d21, #16
    vadd.i32    q4, q4, q6
    vbit        d28, d18, d23
    vqdmulh.s32 q12, q12, q8
    vbit        d29, d18, d23
    vbit        d30, d18, d23
    vqdmulh.s32 q13, q13, q8
    vbit        d31, d18, d23
    vadd.i32    q5, q5, q7
    vadd.i32    q12, q12, q3
    subs        r9, r9, #1
    vadd.i32    q13, q13, q3
    vadd.i32    q6, q6, q7
    \cmp        q14, q14, q12
    \cmp        q15, q15, q13
    vmovn.i32   d28, q14
    vmovn.i32   d29, q15
    vmovn.i16   d22, q14
    vst1.64     {d20-d22}, [r7 :64]
    add         r7, r7, #32
    vst1.64     {d24-d27}, [r7 :64]!
    bgt         4b
    vpop        {d8-d15}
    b           8b
.endm
    ROWL        vcgt.u32
82: ROWL        vcge.u32
    .p2align 4
.Lrq8:
    .float 0.0429, 384.0, 128.0, 0.0
    .float 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0
    .float 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0
    .float 0.0, 1.0, 4.0, 9.0, 16.0, 25.0, 36.0, 49.0
    .float 64.0, 81.0, 100.0, 121.0, 144.0, 169.0, 196.0, 225.0
    .float 0.0, 1.0, 8.0, 27.0, 64.0, 125.0, 216.0, 343.0
    .float 512.0, 729.0, 1000.0, 1331.0, 1728.0, 2197.0, 2744.0, 3375.0
/* this row by f3d_row_c: back to how it was before it was begun */
90: ldr         r9, [r12, #RC_EDGE + 4]
    ldr         r3, [r12, #RC_PITCH]
    add         r9, r9, #1
    ldrd        r0, r1, [r12, #RC_COLOR]
    ldr         lr, [r12, #RC_CUT]
    str         r6, [r12, #RC_EDGE]
    sub         r0, r0, r3
    str         r9, [r12, #RC_EDGE + 4]
    sub         r1, r1, r3
    cmp         lr, #0
    strd        r0, r1, [r12, #RC_COLOR]
    subne       lr, lr, #2
    str         lr, [r12, #RC_CUT]
    pop         {r12, lr}
    b           f3d_rowset_c
/* depth by Z: t as above (q0 q1 q2, and d19 in the cubic), but the depth goes in equal steps along the row, in 1 / 2^30. q4 to q7: 8 pixels, with the id
   of the polygon above it; q8: 8 steps */
.macro ZINIT
    vpush       {d8-d15}
    push        {r4, r5, r8, r10}
    ldr         lr, [r12, #RC_FLAT]
    ldr         r3, [r12, #RC_PIDW]
    cmp         lr, #0
    ldrne       r9, [r12, #RC_FLAT + 4]
    movne       lr, #0
    ldreq       r9, [r6, #0x160]
    ldreq       lr, [r6, #0x210]
    orr         r9, r9, r3
    movw        r3, #0xf120
    movt        r3, #0x0aed
    ldr         r3, [r3, r8, lsl #2]    /* 2^30 / n */
    smull       r4, r5, lr, r3
    cmp         lr, #0
    bge         99f
    mvn         r3, #0xc0000000
    adds        r4, r4, r3
    adc         r5, r5, #0
99: umull       r3, lr, r4, r10
    vmov        d16, r4, r5
    mla         lr, r5, r10, lr
    lsl         r8, r9, #30
    adds        r3, r3, r8
    adc         lr, lr, r9, lsr #2
    vmov        d8, r3, lr
    vmov        d17, d16
    vadd.i64    d9, d8, d16
    vshl.i64    q3, q8, #1
    vshl.i64    q15, q8, #2
    vadd.i64    q5, q4, q3
    vadd.i64    q6, q4, q15
    vshl.i64    q8, q8, #3
    vadd.i64    q7, q5, q15
    pop         {r4, r5, r8, r10}
    sub         r9, r11, r10
    ldr         r7, [r12, #RC_REC]
    add         r9, r9, #7
    lsr         r9, r9, #3
.endm
.macro ROWZ cub
4:  vshrn.i32   d20, q0, #15
    pld         [r0, #128]
    vadd.i32    q0, q0, q1
    vld1.32     {d28-d31}, [r0]!
    vadd.i32    q1, q1, q2
  .if \cub
    vadd.i32    d4, d4, d19
    vadd.i32    d5, d5, d19
  .endif
    vshrn.i64   d24, q4, #30
    vshrn.i64   d25, q5, #30
    vshrn.i64   d26, q6, #30
    vshrn.i64   d27, q7, #30
    vadd.i64    q4, q4, q8
    vadd.i64    q5, q5, q8
    vadd.i64    q6, q6, q8
    vadd.i64    q7, q7, q8
    vshrn.i32   d21, q0, #15
    vadd.i32    q0, q0, q1
    vadd.i32    q1, q1, q2
  .if \cub
    vadd.i32    d4, d4, d19
    vadd.i32    d5, d5, d19
  .endif
    vbit        d28, d18, d23
    vbit        d29, d18, d23
    vbit        d30, d18, d23
    vbit        d31, d18, d23
    subs        r9, r9, #1
    vcgt.u32    q14, q14, q12
    vcgt.u32    q15, q15, q13
    vmovn.i32   d28, q14
    vmovn.i32   d29, q15
    vmovn.i16   d22, q14
    vst1.64     {d20-d22}, [r7 :64]
    add         r7, r7, #32
    vst1.64     {d24-d27}, [r7 :64]!
    bgt         4b
    vpop        {d8-d15}
    b           8b
.endm
50: ZINIT
    ROWZ        0
51: ZINIT
    ROWZ        1
/* t = k w0 / (w1 n - k dw), as in f3d_v8.h (the ground of Mario Kart DS: a quarter of its 3D): one Newton step, two in the last 4 pixels */
30: ldr         lr, [r12, #RC_LE]
    cmp         lr, #3
    beq         90b
    ldr         r0, [r6]
    ldr         r3, [r6, #0xb0]
    vldr        s0, [r6]
    add         r0, r0, r3
    vldr        s1, [r6, #0xb0]
    vmov        d1, r0, r8
    adr         lr, .Lrg
    vcvt.f32.s32 q0, q0                 /* w0 dw w1 n */
    vld1.32     {d16-d19}, [lr :128]    /* 0 ... 7 */
    vmul.f32    s8, s2, s3
    vmov.f32    d5, #8.0
    vmul.f32    d5, d5, d0              /* 8 w0, 8 dw */
    vdup.32     q10, d4[0]
    vmov        d6, d0
    vmov        q11, q10
    vmls.f32    q10, q8, d6[1]
    vmls.f32    q11, q9, d6[1]
    vmul.f32    q12, q8, d6[0]
    vmul.f32    q13, q9, d6[0]
    vdup.32     q8, d5[1]
    vdup.32     q9, d5[0]
    vmov        q0, q10                 /* q0 q1 the divisors, q2 q3 the dividends, q8 q9 their steps */
    vmov        q1, q11
    vmov        q2, q12
    vmov        q3, q13
    cmp         r10, #0
    beq         32f
    mov         r0, r10
31: subs        r0, r0, #8              /* (added one by one: the rounding is then the same) */
    vsub.f32    q0, q0, q8
    vsub.f32    q1, q1, q8
    vadd.f32    q2, q2, q9
    vadd.f32    q3, q3, q9
    bgt         31b
32: ldr         lr, [r12, #RC_LE]
    ldr         r7, [r12, #RC_REC]
    add         r0, r2, r10, lsl #2
    sub         r9, r11, r10            /* pixels left */
    add         r3, r12, #RC_PIDW
    push        {r4, r5}
    add         r4, r6, #0xb0
    cmp         lr, #0
    bne         35f
.macro ROWD cmp
33: vrecpe.f32  q10, q0
    vrecpe.f32  q11, q1
    vrecps.f32  q12, q10, q0
    vrecps.f32  q13, q11, q1
    cmp         r9, #4
    vmul.f32    q10, q10, q12
    vmul.f32    q11, q11, q13
    bgt         34f
    vrecps.f32  q12, q10, q0
    vmul.f32    q10, q10, q12
34: vsub.f32    q0, q0, q8
    vmul.f32    q10, q2, q10
    vsub.f32    q1, q1, q8
    vmul.f32    q11, q3, q11
    vadd.f32    q2, q2, q9
    vcvt.s32.f32 q10, q10, #15
    vadd.f32    q3, q3, q9
    vcvt.s32.f32 q11, q11, #15
    pld         [r0, #128]
    vld1.32     {d28-d31}, [r0]!
    vmovn.i32   d20, q10
    vmovn.i32   d21, q11
    vld1.32     {d22[], d23[]}, [r4]    /* dw */
    vshll.i16   q12, d20, #16
    vshll.i16   q13, d21, #16
    vqdmulh.s32 q12, q12, q11
    vqdmulh.s32 q13, q13, q11
    vld1.32     {d22[], d23[]}, [r6]    /* w0 */
    vbic.i32    q14, #0xff000000
    vadd.i32    q12, q12, q11
    vbic.i32    q15, #0xff000000
    vadd.i32    q13, q13, q11
    vld1.32     {d22[], d23[]}, [r3]    /* the id */
    \cmp        q14, q14, q12
    \cmp        q15, q15, q13
    vorr        q12, q12, q11
    vorr        q13, q13, q11
    vmovn.i32   d28, q14
    vmovn.i32   d29, q15
    vmovn.i16   d22, q14
    subs        r9, r9, #8
    vst1.64     {d20-d22}, [r7 :64]
    add         r7, r7, #32
    vst1.64     {d24-d27}, [r7 :64]!
    bgt         33b
    pop         {r4, r5}
    b           8b
.endm
    ROWD        vcgt.u32
35: ROWD        vcge.u32
    .p2align 4
.Lrg:
    .float 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0

/* What the instructions cost on a Cortex-A7 (measured on the device) decides how this is written: a value taken out of NEON stops everything
 * for 5 cycles and through the memory it does not; vzip / vuzp take 5 or 6 and vst4 16, vtbl only 2; ldrb with lsr #16 3, add + ldrb 2. */
/* the places in the texture (TMP, s16 x 8) of 8 pixels out of t (r0), U0 (q2), V0 (q3), the steps and the width (d2), the sides (d8, d9:
 * d9 and the width are for v with its 3 bits after the point, but for the textures that stop or are mirrored) */
.macro FETCH1 gen
    vld1.16     {d0, d1}, [r0 :128]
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
  .if \gen
    vshr.s16    q9, q9, #3
    ldr         r12, [sp, #32]
    ldr         r6, [r12, #RC_MODE]
    add         r12, r12, #RC_WB
    vld1.16     {d20[], d21[]}, [r12]!
    vld1.16     {d22[], d23[]}, [r12]
    tst         r6, #1
    beq         9f
    vmov.i16    q10, #0
    vmax.s16    q8, q8, q10
    vmin.s16    d16, d16, d8
    vmin.s16    d17, d17, d8
    b           10f
9:  vtst.16     q10, q8, q10
    veor        q8, q8, q10
    vand        d16, d16, d8
    vand        d17, d17, d8
10: tst         r6, #2
    beq         9f
    vmov.i16    q11, #0
    vmax.s16    q9, q9, q11
    vmin.s16    d18, d18, d9
    vmin.s16    d19, d19, d9
    b           10f
9:  vtst.16     q11, q9, q11
    veor        q9, q9, q11
    vand        d18, d18, d9
    vand        d19, d19, d9
10:
  .else
    vand        d16, d16, d8
    vand        d17, d17, d8
    vand        d18, d18, d9
    vand        d19, d19, d9
  .endif
    vmla.i16    q8, q9, d2[2]
    vst1.16     {d16, d17}, [sp :64]
.endm
/* the texels: r6-r12, lr */
.macro FETCH2 pal
    ldm         sp, {r6, r7, r8, r9}
  .if \pal
    add         lr, r4, r9, lsr #16
    uxtah       r12, r4, r9
    add         r11, r4, r8, lsr #16
    uxtah       r10, r4, r8
    ldrb        lr, [lr]
    ldrb        r12, [r12]
    add         r9, r4, r7, lsr #16
    uxtah       r8, r4, r7
    ldrb        r11, [r11]
    ldrb        r10, [r10]
    add         r7, r4, r6, lsr #16
    uxtah       r6, r4, r6
    ldrb        r9, [r9]
    ldrb        r8, [r8]
    ldrb        r7, [r7]
    ldrb        r6, [r6]
    ldr         lr, [r5, lr, lsl #2]
    ldr         r12, [r5, r12, lsl #2]
    ldr         r11, [r5, r11, lsl #2]
    ldr         r10, [r5, r10, lsl #2]
    ldr         r9, [r5, r9, lsl #2]
    ldr         r8, [r5, r8, lsl #2]
    ldr         r7, [r5, r7, lsl #2]
    ldr         r6, [r5, r6, lsl #2]
  .else
    lsr         lr, r9, #16
    uxth        r12, r9
    lsr         r11, r8, #16
    uxth        r10, r8
    ldr         lr, [r4, lr, lsl #2]
    ldr         r12, [r4, r12, lsl #2]
    lsr         r9, r7, #16
    uxth        r8, r7
    ldr         r11, [r4, r11, lsl #2]
    ldr         r10, [r4, r10, lsl #2]
    lsr         r7, r6, #16
    uxth        r6, r6
    ldr         r9, [r4, r9, lsl #2]
    ldr         r8, [r4, r8, lsl #2]
    ldr         r7, [r4, r7, lsl #2]
    ldr         r6, [r4, r6, lsl #2]
  .endif
.endm
/* several colours: the three of each of the 8 pixels (r, g, b), out of t (q0), the bases br, bg, bb and the steps (d3). Two other q: x, y */
.macro COLOURS r g b br bg bb x y
    vqdmulh.s16 \x, q0, d3[0]
    vqdmulh.s16 \y, q0, d3[1]
    vqdmulh.s16 q0, q0, d3[3]
    vadd.i16    \x, \x, \br
    vadd.i16    \y, \y, \bg
    vadd.i16    q0, q0, \bb
    vshrn.i16   \r, \x, #3
    vshrn.i16   \g, \y, #3
    vshrn.i16   \b, q0, #3
.endm
    .p2align 3
.Lrp:
    .byte 0, 8, 16, 24, 1, 9, 17, 25, 4, 12, 20, 28, 5, 13, 21, 29
.macro RUN name alpha kind pal gen
    .global \name
    .hidden \name
    .type \name, %function
    .p2align 4
\name:
    push        {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    vpush       {d8-d15}
    push        {r0}                    /* [sp, #32]: the struct; [sp] to [sp, #31]: what goes through the memory (a multiple of 8) */
    sub         sp, sp, #32
    mov         r12, r0
    add         lr, r0, #RC_WM1
    vld1.16     {d8[]}, [lr]!
    vld1.16     {d9[]}, [lr]!
    vld1.32     {d14[], d15[]}, [lr]    /* the fog's bit */
  .if \kind == 1
    add         lr, r0, #RC_COL
  .if \alpha
    vld1.8      {d12[]}, [lr]!
    vld1.8      {d13[]}, [lr]!
    vld1.8      {d14[]}, [lr]
  .else
    vld1.32     {d12[]}, [lr]           /* r g b 63 */
  .endif
  .endif
    movw        lr, #:lower16:(.Lrp - 21f - 8)
    movt        lr, #:upper16:(.Lrp - 21f - 8)
21: add         lr, pc, lr
    vld1.64     {d10, d11}, [lr]
    ldrd        r4, r5, [r0, #RC_DATA]
30: ldr         lr, [r12, #RC_SET]      /* f3d_rowset, or f3d_rowset_c */
    blx         lr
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
  .elseif \kind == 2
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
4:
  .if \pal >= 2                         /* no texture; 3: a shadow, only where there is a mark and not on its own polygon */
    ldr         r12, [sp, #32]
  .if \kind == 2
    vld1.16     {d0, d1}, [r0 :128]
    vldr        d24, [r12, #RC_B0]
    vmov        d25, d24
    COLOURS     d16, d17, d18, q6, q7, q12, q13, q14
  .else
    vmov        d16, d12
    vmov        d17, d13
    vmov        d18, d14
  .endif
    vldr        d19, [r12, #RC_PA]
    vldr        d21, [r0, #16]
  .if \pal == 3
    vld1.32     {d24-d27}, [r2]
    vldr        d22, [r12, #RC_PID]
    vshrn.i32   d24, q12, #16
    vshrn.i32   d25, q13, #16
    vmov.i8     d27, #0x3f
    vshrn.i16   d24, q12, #8            /* the top byte of the depths */
    vclt.s8     d26, d24, #0
    vand        d24, d24, d27
    vceq.i8     d24, d24, d22
    vand        d21, d21, d26
    vbic        d21, d21, d24
  .endif
    vldr        d23, [r12, #RC_AREF]
    vcgt.u8     d20, d19, d23
    vceq.i8     d22, d19, d31
    vand        d20, d20, d21
    vstr        d20, [r0, #24]
    ldrd        r6, r7, [r0, #24]
    orrs        r8, r6, r7
    beq         8f
  .else
    FETCH1      \gen
    FETCH2      \pal
    stm         sp, {r6, r7, r8, r9, r10, r11, r12, lr}
    ldr         r12, [sp, #32]
  .if \kind == 2
    vldr        d24, [r12, #RC_B0]
    vmov        d25, d24
    COLOURS     d26, d27, d28, q6, q7, q12, q13, q14
  .endif
    vld4.8      {d16, d17, d18, d19}, [sp :64]     /* R G B A */
    vldr        d22, [r12, #RC_PA]
    vldr        d23, [r12, #RC_AREF]
    vldr        d21, [r0, #16]
    vaddl.u8    q12, d22, d19
    vmlal.u8    q12, d22, d19
    vshrn.i16   d19, q12, #5            /* its alpha, with the polygon's */
    vcgt.u8     d20, d19, d23
    vceq.i8     d22, d19, d31           /* opaque */
    vand        d20, d20, d21
    vstr        d20, [r0, #24]
    ldrd        r6, r7, [r0, #24]
    orrs        r8, r6, r7
    beq         8f
  .if \kind == 2
    vaddl.u8    q0, d26, d16
    vaddl.u8    q12, d27, d17
    vmlal.u8    q0, d26, d16
    vmlal.u8    q12, d27, d17
    vaddl.u8    q15, d28, d18
    vshrn.i16   d16, q0, #6
    vmlal.u8    q15, d28, d18
    vshrn.i16   d17, q12, #6
    vshrn.i16   d18, q15, #6
    vmov.i8     d31, #31
  .else
    vaddl.u8    q0, d12, d16
    vaddl.u8    q12, d13, d17
    vmlal.u8    q0, d12, d16
    vmlal.u8    q12, d13, d17
    vaddl.u8    q13, d14, d18
    vshrn.i16   d16, q0, #6
    vmlal.u8    q13, d14, d18
    vshrn.i16   d17, q12, #6
    vshrn.i16   d18, q13, #6
  .endif
  .endif
    ldrd        r8, r9, [r12, #RC_IDK]  /* r9: the polygon's alpha is 31, so its pixels can be opaque */
    vldr        d21, [r12, #RC_FOG8]
    orr         r3, r3, #1
    cmp         r9, #0
    beq         5f
    vand        d23, d20, d22
    vstr        d23, [r0, #24]
    ldrd        r6, r7, [r0, #24]
    and         r6, r6, r7
    cmn         r6, #1
    bne         5f
    vorr        d19, d19, d21           /* all opaque: stored as they are */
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
    vmull.u8    q0, d17, d29
    vmlal.u8    q0, d25, d30
    vshrn.i16   d17, q0, #5
    vmull.u8    q0, d18, d29
    vmlal.u8    q0, d26, d30
    vld1.8      {d30}, [r8]
    vshrn.i16   d18, q0, #5
    vldr        d0, [r12, #RC_PID]
    vceq.i8     d28, d30, d0
    vorr        d29, d27, d22
    vbic        d28, d28, d22
    vand        d29, d29, d21
    vbic        d20, d20, d28           /* the same translucent polygon is there already: not again */
    vorr        d23, d23, d29
    vbit        d24, d16, d20
    vbit        d25, d17, d20
    vbit        d26, d18, d20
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
4:
  .if \pal == 2                          /* no texture */
  .if \kind == 2
    vld1.16     {d0, d1}, [r0 :128]
    COLOURS     d16, d17, d18, q6, q7, q12, q10, q11
    vmov.i8     d19, #31
    vmov.i8     d26, #2
    vldr        d20, [r0, #16]
    vorr        d19, d19, d30
    vadd.i8     d27, d10, d26
    vstr        d20, [r0, #24]
    vadd.i8     d26, d11, d26
    ldrd        r6, r7, [r0, #24]
    vtbl.8      d20, {d16, d17, d18, d19}, d10
    and         r8, r6, r7
    vtbl.8      d21, {d16, d17, d18, d19}, d27
    cmn         r8, #1
    vtbl.8      d22, {d16, d17, d18, d19}, d11
    vtbl.8      d23, {d16, d17, d18, d19}, d26
  .else
    vorr        d16, d12, d14
    ldrd        r6, r7, [r0, #16]
    vmov        d17, d16
    and         r8, r6, r7
    vmov        q9, q8
    strd        r6, r7, [r0, #24]
    cmn         r8, #1
  .endif
  .else
    FETCH1      \gen
    FETCH2      \pal
  .if \kind == 2
    stm         sp, {r6, r7, r8, r9, r10, r11, r12, lr}
    COLOURS     d28, d29, d0, q6, q7, q12, q10, q11
    vld4.8      {d16, d17, d18, d19}, [sp :64]     /* R G B A */
    vldr        d21, [r0, #16]
    vcgt.u8     d20, d19, d31
    vaddl.u8    q11, d28, d16
    vaddl.u8    q13, d29, d17
    vand        d20, d20, d21
    vmlal.u8    q11, d28, d16
    vmlal.u8    q13, d29, d17
    vaddl.u8    q14, d0, d18
    vstr        d20, [r0, #24]
    vmlal.u8    q14, d0, d18
    vshrn.i16   d16, q11, #6            /* the light: (c + T + c T) >> 6 */
    vshrn.i16   d17, q13, #6
    vmov.i8     d26, #2
    vshrn.i16   d18, q14, #6
    vorr        d19, d19, d30
    vadd.i8     d27, d10, d26
    ldrd        r6, r7, [r0, #24]
    vadd.i8     d26, d11, d26
    vtbl.8      d20, {d16, d17, d18, d19}, d10     /* the pixels put together again */
    and         r8, r6, r7
    vtbl.8      d21, {d16, d17, d18, d19}, d27
    cmn         r8, #1
    vtbl.8      d22, {d16, d17, d18, d19}, d11
    vtbl.8      d23, {d16, d17, d18, d19}, d26
  .else
    vmov        d16, r6, r7
    vmov        d17, r8, r9
    vmov        d18, r10, r11
    vmov        d19, r12, lr
    vldr        d21, [r0, #16]
    vcgt.u32    q11, q8, q15
    vcgt.u32    q13, q9, q15
    vmovn.i32   d22, q11
    vmovn.i32   d23, q13
  .if \kind == 1
    vaddl.u8    q0, d16, d12            /* the 4 bytes of each pixel together: the alpha, times 63, stays as it is */
    vmovn.i16   d20, q11
    vaddl.u8    q11, d17, d12
    vand        d20, d20, d21
    vaddl.u8    q13, d18, d12
    vaddl.u8    q14, d19, d12
    vstr        d20, [r0, #24]
    vmlal.u8    q0, d16, d12
    vmlal.u8    q11, d17, d12
    vmlal.u8    q13, d18, d12
    ldrd        r6, r7, [r0, #24]
    vmlal.u8    q14, d19, d12
    vshrn.i16   d16, q0, #6
    vshrn.i16   d17, q11, #6
    vshrn.i16   d18, q13, #6
    vshrn.i16   d19, q14, #6
    and         r8, r6, r7
    vorr        q8, q8, q7
    cmn         r8, #1
    vorr        q9, q9, q7
  .else
    vmovn.i16   d20, q11
    vorr        q8, q8, q7
    vand        d20, d20, d21
    vorr        q9, q9, q7
    vstr        d20, [r0, #24]
    ldrd        r6, r7, [r0, #24]
    and         r8, r6, r7
    cmn         r8, #1
  .endif
  .endif
  .endif
    bne         7f
    add         r12, r0, #32
    orr         r3, r3, #1
  .if \kind == 2
    vst1.32     {d20-d23}, [r1]!
    vld1.64     {d16-d19}, [r12 :128]
    vst1.32     {d16-d19}, [r2]!
  .else
    vst1.32     {d16-d19}, [r1]!
    vld1.64     {d20-d23}, [r12 :128]
    vst1.32     {d20-d23}, [r2]!
  .endif
6:  sub         r3, r3, #4
    add         r0, r0, #64
    cmp         r3, #4
    bge         3b
    b           20f
8:  sub         r3, r3, #4
18: add         r0, r0, #64
    cmp         r3, #4
    add         r1, r1, #32
    add         r2, r2, #32
    bge         3b
    b           20f
7:  ldrd        r8, r9, [r0, #16]       /* only a part of them */
    bic         r8, r8, r6
    bic         r9, r9, r7
    orrs        r8, r8, r9
    orrne       r3, r3, #2
    orrs        r6, r6, r7
    subeq       r3, r3, #4
    beq         18b
    orr         r3, r3, #1
    vldr        d26, [r0, #24]
    add         r12, r0, #32
    vmovl.s8    q14, d26
    vmovl.s16   q13, d28
    vmovl.s16   q14, d29
  .if \kind == 2
    vld1.32     {d16-d19}, [r1]
    vbit        q8, q10, q13
    vbit        q9, q11, q14
    vst1.32     {d16-d19}, [r1]!
    vld1.64     {d20-d23}, [r12 :128]
    vld1.32     {d16-d19}, [r2]
    vbit        q8, q10, q13
    vbit        q9, q11, q14
    vst1.32     {d16-d19}, [r2]!
  .else
    vld1.32     {d20-d23}, [r1]
    vbit        q10, q8, q13
    vbit        q11, q9, q14
    vst1.32     {d20-d23}, [r1]!
    vld1.64     {d16-d19}, [r12 :128]
    vld1.32     {d20-d23}, [r2]
    vbit        q10, q8, q13
    vbit        q11, q9, q14
    vst1.32     {d20-d23}, [r2]!
  .endif
    b           6b
  .endif
    .p2align 2
20: ldr         r12, [sp, #32]
    ldr         lr, [r12, #RC_FLAGS]
    orr         lr, lr, r3
    str         lr, [r12, #RC_FLAGS]
    b           30b
40: add         sp, sp, #36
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

    RUN f3d_run_cn, 0, 1, 2, 0
    RUN f3d_run_gn, 0, 2, 2, 0
    RUN f3d_run_tcn, 1, 1, 2, 0
    RUN f3d_run_tgn, 1, 2, 2, 0
    RUN f3d_run_ts, 1, 1, 3, 0
    .global f3d_run_mark
    .hidden f3d_run_mark
    .type f3d_run_mark, %function
    .p2align 4
f3d_run_mark:
    push        {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    vpush       {d8-d15}
    sub         sp, sp, #4
    mov         r12, r0
1:  bl          f3d_rowset
    cmp         r3, #0
    bne         1b                      /* (a row that f3d_rc.div has done) */
    add         sp, sp, #4
    vpop        {d8-d15}
    pop         {r4, r5, r6, r7, r8, r9, r10, r11, pc}
    .size f3d_run_mark, .-f3d_run_mark
/* Opaque polygons with a texture whose rows have 8 pixels at most (2.7 on average in Ultimate Spider-Man): f3d_tiny.h says why they are apart. Groups
 * of 4, in one pass, the 4 bytes of each pixel together; a row of one pixel without NEON's division.
 * r4 texture, r5 palette, r6 edge, r7 pixels of the row, r8 r9 the picture's rows, r10 r11 the row's pixels, r12 struct f3d_rc;
 * d2 the steps of u v and the width, d3 of the colours, q2 U0, q5 V0, d8 d9 the sides, d12 the light, d13 something drawn, q7 fog, q14 id, q15 alpha */
    .p2align 4
.Lsl:   /* so many pixels */
    .word 0, 0, 0, 0, -1, 0, 0, 0, -1, -1, 0, 0, -1, -1, -1, 0, -1, -1, -1, -1
.Lsf:
    .float 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0
.Lsk:
    .word 0, 1, 2, 3, 0, 1, 4, 9, 16, 24, 32, 40
/* 4 pixels from the k-th: t in q\tq */
.macro SBODY tq k kind pal gen
    vshl.i32    q8, q\tq, #16
    add         r0, r6, #0xb0
    vld1.32     {d18[], d19[]}, [r0]
    vqdmulh.s32 q8, q8, q9
    vld1.32     {d20[], d21[]}, [r6]
  .if \k
    add         r1, r11, #16
    vld1.32     {d22, d23}, [r1]
    sub         r3, r7, #4
  .else
    vld1.32     {d22, d23}, [r11]
    cmp         r7, #4
    mov         r3, r7
    movhi       r3, #4
  .endif
    ldr         r2, [r12, #RC_LE]
    vadd.i32    q8, q8, q10             /* w */
    vdup.32     q12, r2
    ldr         lr, [r12, #RC_SET]      /* .Lsl */
    add         lr, lr, r3, lsl #4
    vmov        q9, q11
    vsub.i32    q12, q8, q12            /* ("nearer or equal": farther than w - 1) */
    vbic.i32    q9, #0xff000000
    vld1.32     {d20, d21}, [lr :128]
    vcgt.s32    q9, q9, q12
    vand        q9, q9, q10             /* what is to be drawn */
    vorr        d20, d18, d19
    vst1.32     {d20}, [sp :64]
    ldrd        r0, r1, [sp]
    orrs        r0, r0, r1
    beq         66f
    vorr        q8, q8, q14
    ldr         r0, [r12, #RC_EMARK]
    cmp         r0, #0
    beq         61f
    ldr         r0, [r6, #1760]         /* edge marking: the first lo and the last hi pixels */
    ldr         lr, [r12, #RC_SET]      /* .Lsl */
    uxth        r1, r0
    subs        r2, r7, r0, lsr #16
    movlo       r2, r7
  .if \k
    subs        r1, r1, #4
    movlt       r1, #0
    subs        r2, r2, #4
    movlt       r2, #0
  .endif
    cmp         r1, #4
    movhi       r1, #4
    cmp         r2, #4
    movhi       r2, #4
    add         r1, lr, r1, lsl #4
    add         r2, lr, r2, lsl #4
    vld1.32     {d20, d21}, [r1 :128]
    vld1.32     {d24, d25}, [r2 :128]
    vorn        q10, q10, q12
    vmov.i32    q12, #0x40000000
    vand        q10, q10, q12
    vorr        q8, q8, q10
61: vmovn.i32   d20, q\tq
    vmull.s16   q12, d20, d2[0]
    vmull.s16   q13, d20, d2[1]
    vaddhn.i32  d21, q12, q2
    vaddhn.i32  d24, q13, q5
    vshr.s16    d21, d21, #3
  .if \gen
    vshr.s16    d24, d24, #3
    ldr         r0, [r12, #RC_MODE]
    add         r1, r12, #RC_WB
    vld1.16     {d25[]}, [r1]!
    vld1.16     {d26[]}, [r1]
    vmov.i16    d27, #0
    tst         r0, #1
    beq         62f
    vmax.s16    d21, d21, d27
    vmin.s16    d21, d21, d8
    b           63f
62: vtst.16     d25, d21, d25
    veor        d21, d21, d25
    vand        d21, d21, d8
63: tst         r0, #2
    beq         64f
    vmax.s16    d24, d24, d27
    vmin.s16    d24, d24, d9
    b           65f
64: vtst.16     d26, d24, d26
    veor        d24, d24, d26
    vand        d24, d24, d9
65:
  .else
    vand        d21, d21, d8
    vand        d24, d24, d9
  .endif
    vmla.i16    d21, d24, d2[2]
    vst1.16     {d21}, [sp :64]
    ldrd        r0, r1, [sp]
  .if \pal
    add         r3, r4, r1, lsr #16
    uxtah       r2, r4, r1
    add         r1, r4, r0, lsr #16
    uxtah       r0, r4, r0
    ldrb        r3, [r3]
    ldrb        r2, [r2]
    ldrb        r1, [r1]
    ldrb        r0, [r0]
    ldr         r3, [r5, r3, lsl #2]
    ldr         r2, [r5, r2, lsl #2]
    ldr         r1, [r5, r1, lsl #2]
    ldr         r0, [r5, r0, lsl #2]
  .else
    lsr         r3, r1, #16
    uxth        r2, r1
    lsr         r1, r0, #16
    uxth        r0, r0
    ldr         r3, [r4, r3, lsl #2]
    ldr         r2, [r4, r2, lsl #2]
    ldr         r1, [r4, r1, lsl #2]
    ldr         r0, [r4, r0, lsl #2]
  .endif
    vmov        d25, r2, r3
    vmov        d24, r0, r1
    vcgt.u32    q13, q12, q15
    vand        q9, q9, q13
  .if \kind == 1
    vaddl.u8    q10, d24, d12
    vaddl.u8    q13, d25, d12
    vmlal.u8    q10, d24, d12
    vmlal.u8    q13, d25, d12
    vshrn.i16   d24, q10, #6
    vshrn.i16   d25, q13, #6
  .elseif \kind == 2
    vmov        d27, d20                /* t */
    vdup.16     d20, d27[0]
    vdup.16     d21, d27[1]
    vqdmulh.s16 d20, d20, d3
    vqdmulh.s16 d21, d21, d3
    vdup.16     d26, d27[2]
    vdup.16     d27, d27[3]
    vadd.i16    d20, d20, d12
    vadd.i16    d21, d21, d12
    vqdmulh.s16 d26, d26, d3
    vqdmulh.s16 d27, d27, d3
    vshrn.i16   d20, q10, #3            /* the light of two pixels: r g b 63 */
    vadd.i16    d26, d26, d12
    vadd.i16    d27, d27, d12
    vshrn.i16   d21, q13, #3
    vaddl.u8    q13, d24, d20
    vmlal.u8    q13, d24, d20
    vshrn.i16   d24, q13, #6
    vaddl.u8    q13, d25, d21
    vmlal.u8    q13, d25, d21
    vshrn.i16   d25, q13, #6
  .endif
    vorr        d20, d18, d19
    vorr        q12, q12, q7
    vorr        d13, d13, d20
  .if \k
    add         r1, r10, #16
    vld1.32     {d26, d27}, [r1]
    vbit        q13, q12, q9
    vst1.32     {d26, d27}, [r1]
    vbit        q11, q8, q9
    add         r1, r11, #16
    vst1.32     {d22, d23}, [r1]
  .else
    vld1.32     {d26, d27}, [r10]
    vbit        q13, q12, q9
    vst1.32     {d26, d27}, [r10]
    vbit        q11, q8, q9
    vst1.32     {d22, d23}, [r11]
  .endif
66:
.endm
.macro SMALL name kind pal gen
    .global \name
    .hidden \name
    .type \name, %function
    .p2align 4
\name:
    push        {r4, r5, r6, r7, r8, r9, r10, r11, lr}
    vpush       {d8-d15}
    sub         sp, sp, #12
    mov         r12, r0
    add         lr, r0, #RC_WM1
    vld1.16     {d8[]}, [lr]!
    vld1.16     {d9[]}, [lr]!
    vld1.32     {d14[], d15[]}, [lr]
    add         lr, r0, #RC_ARW
    vmov.i32    d13, #0
    vld1.32     {d30[], d31[]}, [lr]
    add         lr, r0, #RC_COL
    vld1.32     {d12[]}, [lr]
    add         lr, r0, #RC_PIDW
    vld1.32     {d28[], d29[]}, [lr]
    ldrd        r4, r5, [r0, #RC_DATA]
    ldrd        r8, r9, [r0, #RC_COLOR]
    ldr         r6, [r0, #RC_EDGE]
    sub         r6, r6, #4
    movw        lr, #:lower16:(.Lsl - 49f - 8)
    movt        lr, #:upper16:(.Lsl - 49f - 8)
49: add         lr, pc, lr
    str         lr, [r12, #RC_SET]
    b           51f
    .p2align 3
50: ldr         r0, [r12, #RC_PITCH]
    add         r8, r8, r0
    add         r9, r9, r0
51: ldr         r1, [r12, #RC_EDGE + 4]
    add         r6, r6, #4
    subs        r1, r1, #1
    blt         59f
    str         r1, [r12, #RC_EDGE + 4]
    ldr         r7, [r6, #1584]
    ldr         r0, [r6, #1408]
    cmp         r1, #2
    ldr         r2, [r6, #1416]
    uxth        r0, r0
    uxth        r2, r2
    movlo       r2, r0
    add         r10, r8, r0, lsl #2
    add         r11, r9, r0, lsl #2
    ldr         r0, [r12, #RC_PITCH]
    add         r1, r9, r0, lsl #1
    pld         [r1, r2, lsl #2]
    add         r1, r8, r0, lsl #1
    pldw        [r1, r2, lsl #2]
    uxth        r7, r7
    vldr        s4, [r6, #880]
    vldr        s0, [r6, #704]
    cmp         r7, #1
    blo         50b
  .if \gen == 0
    beq         55f
  .endif
    vldr        s5, [r12, #RC_LANE + 4]
    vcgt.s16    d1, d2, #0
    vshll.s16   q8, d0, #15
    vshll.s16   q9, d1, #10
    vsub.i32    q8, q8, q9
  .if \kind == 2
    ldr         r0, [r6, #1584]
    ldr         r1, [r6, #1408]
    ldr         r2, [r6, #1232]
    ldr         r3, [r6, #1056]
    lsr         r0, r0, #16
    lsr         r1, r1, #16
    vmov        d3, r2, r0              /* dr dg db 0 */
    orr         r1, r1, #0x1f80000      /* 63 << 3, for the alpha */
    vmov        d12, r3, r1             /* r g b */
  .endif
    vdup.32     q2, d16[0]
    vdup.32     q5, d16[1]
    cmp         r7, #1
    vmov.i32    q0, #0
    beq         54f
    vldr        s0, [r6]
    vldr        s1, [r6, #0xb0]
    cmp         r7, #5
    ldr         r0, [r6]
    ldr         r1, [r6, #0xb0]
    ldr         lr, [r12, #RC_SET]
    vcvt.f32.s32 d0, d0
    add         lr, lr, #80             /* .Lsf */
    blo         52f
    cmp         r1, #0
    mov         r2, r1
    rsblt       r2, r1, #0
    mov         r3, r0
    addlt       r3, r0, r1
    umull       r2, r1, r2, r7
    cmp         r1, #0
    bne         53f
    cmp         r2, r3
    bhi         53f
    vmov.f32    s4, #0.5                /* (d2 is needed again below) */
    vmov.f32    s6, #1.0
    vmov.f32    s7, s0
    ldr         r2, [r12, #RC_INV]
    vfma.f32    s7, s1, s4
    add         r2, r2, r7, lsl #2
    add         lr, lr, #32             /* .Lsk */
    vdiv.f32    s7, s1, s7
    vld1.32     {d16-d19}, [lr :128]!
    vldr        s5, [r2]
    vld1.32     {d20, d21}, [lr :128]
    vsub.f32    s0, s6, s7
    vmul.f32    s1, s7, s5
    vmul.f32    s0, s0, s5
    vmul.f32    s1, s1, s5
    vcvt.s32.f32 d0, d0, #30            /* t(k) = A k + B k^2 */
    vdup.32     q11, d0[0]
    vdup.32     q12, d0[1]
    vmul.i32    q0, q8, q11
    vmul.i32    q13, q10, q12
    vshl.i32    q11, q11, #2
    vmla.i32    q0, q9, q12
    vadd.i32    q13, q13, q11
    vadd.i32    q3, q0, q13
    vshr.s32    q0, q0, #15
    vshr.s32    q3, q3, #15
    b           56f
53: ldr         r1, [r6, #0xb0]         /* 5 to 8 pixels, by a division */
    add         r0, r0, r1
    vmov        d20, r0, r7
    vld1.32     {d16-d19}, [lr]
    vcvt.f32.s32 d20, d20
    vrev64.32   d21, d20
    vmul.f32    d20, d20, d21
    vdup.32     q10, d20[0]
    vmov        q11, q10
    vmls.f32    q10, q8, d0[1]
    vmls.f32    q11, q9, d0[1]
    vmul.f32    q8, q8, d0[0]
    vmul.f32    q9, q9, d0[0]
    vrecpe.f32  q12, q10
    vrecpe.f32  q13, q11
    vrecps.f32  q0, q12, q10
    vrecps.f32  q3, q13, q11
    vmul.f32    q12, q12, q0
    vmul.f32    q13, q13, q3
    vmul.f32    q0, q8, q12
    vmul.f32    q3, q9, q13
    vcvt.s32.f32 q0, q0, #15
    vcvt.s32.f32 q3, q3, #15
    b           56f
52: add         r0, r0, r1              /* 2 to 4 */
    vmov        d20, r0, r7
    vld1.32     {d16, d17}, [lr]
    vcvt.f32.s32 d20, d20
    vmul.f32    q9, q8, d0[0]
    vrev64.32   d21, d20
    vmul.f32    d20, d20, d21           /* w1 n */
    vdup.32     q10, d20[0]
    vmls.f32    q10, q8, d0[1]
    vrecpe.f32  q11, q10
    vrecps.f32  q12, q11, q10
    vmul.f32    q11, q11, q12
    vrecps.f32  q12, q11, q10
    vmul.f32    q11, q11, q12
    vmul.f32    q9, q9, q11
    vcvt.s32.f32 q0, q9, #15
    b           54f
56: vldr        s4, [r6, #880]          /* (the steps again) */
    vldr        s5, [r12, #RC_LANE + 4]
  .if \kind == 2
    ldr         r0, [r6, #1584]
    ldr         r2, [r6, #1232]
    lsr         r0, r0, #16
    vmov        d3, r2, r0
  .endif
54: SBODY       0, 0, \kind, \pal, \gen
    cmp         r7, #4
    bls         50b
    SBODY       3, 1, \kind, \pal, \gen
    b           50b
  .if \gen == 0
55: ldr         r0, [r11]               /* one pixel: t = 0 */
    ldr         r1, [r6]
    ldr         r2, [r12, #RC_LE]
    bic         r0, r0, #0xff000000
    sub         r3, r1, r2
    cmp         r0, r3
    ble         50b
    ldr         r2, [r6, #704]
    ldrh        r3, [r12, #RC_WM1]
    ldrh        lr, [r12, #RC_WM1 + 2]
    and         r3, r3, r2, lsr #4
    and         lr, lr, r2, lsr #17
    ldr         r2, [r12, #RC_LANE + 4]
    mla         r3, lr, r2, r3
  .if \pal
    ldrb        r3, [r4, r3]
    ldr         r2, [r5, r3, lsl #2]
  .else
    ldr         r2, [r4, r3, lsl #2]
  .endif
    ldr         lr, [r12, #RC_ARW]
    cmp         r2, lr
    bls         50b
    vmov        s0, r2
  .if \kind == 1
    vaddl.u8    q8, d0, d12
    vmlal.u8    q8, d0, d12
    vshrn.i16   d0, q8, #6
  .elseif \kind == 2
    ldr         r3, [r6, #1408]
    ldr         r2, [r6, #1056]
    lsr         r3, r3, #16
    orr         r3, r3, #0x1f80000
    vmov        d6, r2, r3
    vshrn.i16   d6, q3, #3
    vaddl.u8    q8, d0, d6
    vmlal.u8    q8, d0, d6
    vshrn.i16   d0, q8, #6
  .endif
    ldr         r0, [r12, #RC_PIDW]
    ldr         r2, [r12, #RC_EMARK]
    orr         r1, r1, r0
    cmp         r2, #0
    beq         57f
    ldr         r0, [r6, #1760]
    lsl         r2, r0, #16
    lsr         r0, r0, #16
    cmp         r0, #1
    cmpne       r2, #0
    beq         58f
    orr         r1, r1, #0x40000000
    b           57f
58: cmp         r0, #1
    orreq       r1, r1, #0x40000000
57: vorr        d0, d0, d14
    str         r1, [r11]
    vmov.i8     d13, #1
    vst1.32     {d0[0]}, [r10]
    b           50b
  .endif
59: vst1.32     {d13}, [sp :64]
    ldrd        r0, r1, [sp]
    ldr         r2, [r12, #RC_FLAGS]
    orrs        r0, r0, r1
    orrne       r2, r2, #1
    str         r2, [r12, #RC_FLAGS]
    add         sp, sp, #12
    vpop        {d8-d15}
    pop         {r4, r5, r6, r7, r8, r9, r10, r11, pc}
    .size \name, .-\name
.endm
    SMALL f3d_small_w32, 0, 0, 0
    SMALL f3d_small_wp, 0, 1, 0
    SMALL f3d_small_c32, 1, 0, 0
    SMALL f3d_small_cp, 1, 1, 0
    SMALL f3d_small_g32, 2, 0, 0
    SMALL f3d_small_gp, 2, 1, 0
    SMALL f3d_small_w32g, 0, 0, 1
    SMALL f3d_small_wpg, 0, 1, 1
    SMALL f3d_small_c32g, 1, 0, 1
    SMALL f3d_small_cpg, 1, 1, 1
    SMALL f3d_small_g32g, 2, 0, 1
    SMALL f3d_small_gpg, 2, 1, 1
/* void f3d_level_line(u32 *sh, const u16 *columns, const void *row, const u32 *pal, u8 *cls, u32 groups, const u8 *light): f3d_level.h, a line of the texture
 * ready for the rows that use it: the texels, times the light (r g b 63; 0: the light is at its full), and the class of each group of 8. Only for
 * polygons with alpha 31. _32: colours from the texture, _p: from a palette */
.macro LVLINE name pal
    .global \name
    .hidden \name
    .type \name, %function
    .p2align 4
\name:
    push        {r0, r4, r5, r6, r7, r8, r9, r10, r11, lr}
    ldr         r12, [sp, #48]
    vmov.i32    d30, #0
    cmp         r12, #0
    beq         1f
    vld1.32     {d30}, [r12]
1:  ldrh        r5, [r1, #2]
    ldrh        r4, [r1], #16
    ldrh        r6, [r1, #-12]
    ldrh        r7, [r1, #-10]
    ldrh        r8, [r1, #-8]
    ldrh        r9, [r1, #-6]
    ldrh        r10, [r1, #-4]
    ldrh        r11, [r1, #-2]
  .if \pal
    ldrb        r4, [r2, r4]
    ldrb        r5, [r2, r5]
    ldrb        r6, [r2, r6]
    ldrb        r7, [r2, r7]
    ldrb        r8, [r2, r8]
    ldrb        r9, [r2, r9]
    ldrb        r10, [r2, r10]
    ldrb        r11, [r2, r11]
    ldr         r4, [r3, r4, lsl #2]
    ldr         r5, [r3, r5, lsl #2]
    ldr         r6, [r3, r6, lsl #2]
    ldr         r7, [r3, r7, lsl #2]
    ldr         r8, [r3, r8, lsl #2]
    ldr         r9, [r3, r9, lsl #2]
    ldr         r10, [r3, r10, lsl #2]
    ldr         r11, [r3, r11, lsl #2]
  .else
    ldr         r4, [r2, r4, lsl #2]
    ldr         r5, [r2, r5, lsl #2]
    ldr         r6, [r2, r6, lsl #2]
    ldr         r7, [r2, r7, lsl #2]
    ldr         r8, [r2, r8, lsl #2]
    ldr         r9, [r2, r9, lsl #2]
    ldr         r10, [r2, r10, lsl #2]
    ldr         r11, [r2, r11, lsl #2]
  .endif
    and         r12, r4, r5
    orr         lr, r4, r5
    and         r12, r12, r6
    orr         lr, lr, r6
    and         r12, r12, r7
    orr         lr, lr, r7
    and         r12, r12, r8
    orr         lr, lr, r8
    and         r12, r12, r9
    orr         lr, lr, r9
    and         r12, r12, r10
    orr         lr, lr, r10
    and         r12, r12, r11
    orr         lr, lr, r11
    mvn         r12, r12
    tst         lr, #0x1f000000
    ldr         lr, [sp, #40]
    beq         3f                      /* no alpha in any: nothing to draw */
    tst         r12, #0x1f000000
    moveq       r12, #3                 /* all opaque */
    movne       r12, #2
    strb        r12, [lr], #1
    str         lr, [sp, #40]
    ldr         r12, [sp, #48]
    cmp         r12, #0
    beq         2f
    vmov        d16, r4, r5
    vmov        d17, r6, r7
    vmov        d18, r8, r9
    vmov        d19, r10, r11
    vaddl.u8    q10, d16, d30
    vaddl.u8    q11, d17, d30
    vaddl.u8    q12, d18, d30
    vaddl.u8    q13, d19, d30
    vmlal.u8    q10, d16, d30
    vmlal.u8    q11, d17, d30
    vmlal.u8    q12, d18, d30
    vmlal.u8    q13, d19, d30
    vshrn.i16   d16, q10, #6
    vshrn.i16   d17, q11, #6
    vshrn.i16   d18, q12, #6
    vshrn.i16   d19, q13, #6
    vst1.32     {d16-d19}, [r0]!
    ldr         r12, [sp, #44]
    subs        r12, r12, #1
    str         r12, [sp, #44]
    bgt         1b
    pop         {r0, r4, r5, r6, r7, r8, r9, r10, r11, pc}
2:  stm         r0!, {r4, r5, r6, r7, r8, r9, r10, r11}
    ldr         r12, [sp, #44]
    subs        r12, r12, #1
    str         r12, [sp, #44]
    bgt         1b
    pop         {r0, r4, r5, r6, r7, r8, r9, r10, r11, pc}
3:  mov         r12, #1
    strb        r12, [lr], #1
    str         lr, [sp, #40]
    add         r0, r0, #32
    ldr         r12, [sp, #44]
    subs        r12, r12, #1
    str         r12, [sp, #44]
    bgt         1b
    pop         {r0, r4, r5, r6, r7, r8, r9, r10, r11, pc}
    .size \name, .-\name
.endm
    LVLINE f3d_level_line_32, 0
    LVLINE f3d_level_line_p, 1
/* in the place of f3d_rowset: a row by f3d_row_c (depth by Z, or one depth for the whole polygon) */
    .global f3d_rowset_c
    .hidden f3d_rowset_c
    .type f3d_rowset_c, %function
f3d_rowset_c:
    push        {r12, lr}
    mov         r0, r12
    bl          f3d_row_c
    pop         {r12, lr}
    mov         r3, r0
    ldr         r0, [r12, #RC_REC]
    ldr         r1, [r12, #RC_OUT]
    ldr         r2, [r12, #RC_OUT + 4]
    ldr         r6, [r12, #RC_OUT + 8]
    bx          lr
    .size f3d_rowset_c, .-f3d_rowset_c
/* u32 f3d_level_row(struct f3d_lv *): groups of 8 pixels of a row of f3d_level.h whose colours are ready (classes: 1 nothing, 2 mixed,
 * 3 all opaque). Gives back how many are left: a mixed group of a translucent polygon is for the C (which goes on after it) */
#define LV_MK 16
#define LV_N 20
#define LV_ALPHA 24
#define LV_LE 28
#define LV_ANY 32
#define LV_W 40
#define LV_TAIL 56
.macro LVROW cmp
1:  ldrb        r6, [r3], #1
    cmp         r6, #2
    blo         7f
    bne         2f
    cmp         r7, #0
    bne         8f
2:  vld1.32     {d16-d19}, [r0]
    vld1.32     {d20-d23}, [r2]!
    pld         [r0, #96]
    vbic.i32    q8, #0xff000000
    vbic.i32    q9, #0xff000000
    \cmp        q8, q8, q0
    \cmp        q9, q9, q0
    bne         3f
    vcgt.u32    q12, q10, q1            /* (mixed: the holes) */
    vcgt.u32    q13, q11, q1
    vand        q8, q8, q12
    vand        q9, q9, q13
3:  vmovn.i32   d24, q8
    vmovn.i32   d25, q9
    subs        r5, r5, #1
    vmovn.i16   d24, q12
    bne         4f
    vand        d24, d24, d6            /* past the end of the row */
    vmovl.s8    q13, d24
    vmovl.s16   q8, d26
    vmovl.s16   q9, d27
4:  vst1.8      {d24}, [r4]
    vorr        q10, q10, q2
    ldrd        r8, r9, [r4], #8
    vorr        q11, q11, q2
    and         r12, r8, r9
    cmn         r12, #1
    bne         5f
    vst1.32     {d20-d23}, [r1]!
    orr         lr, lr, #1
    vst1.32     {d28-d31}, [r0]!
    cmp         r5, #0
    bne         1b
    b           9f
5:  orrs        r12, r8, r9
    beq         6f
    vld1.32     {d24-d27}, [r1]
    orr         lr, lr, #1
    vbit        q12, q10, q8
    vbit        q13, q11, q9
    vst1.32     {d24-d27}, [r1]
    vld1.32     {d20-d23}, [r0]
    vbit        q10, q14, q8
    vbit        q11, q14, q9
    vst1.32     {d20-d23}, [r0]
6:  add         r1, r1, #32
    add         r0, r0, #32
    cmp         r5, #0
    bne         1b
    b           9f
7:  mov         r8, #0
    mov         r9, #0
    subs        r5, r5, #1
    add         r0, r0, #32
    strd        r8, r9, [r4], #8
    add         r1, r1, #32
    add         r2, r2, #32
    bne         1b
    b           9f
8:  sub         r3, r3, #1
    b           9f
.endm
    .global f3d_level_row
    .hidden f3d_level_row
    .type f3d_level_row, %function
    .p2align 4
f3d_level_row:
    push        {r0, r4, r5, r6, r7, r8, r9, lr}
    mov         r12, r0
    add         lr, r12, #LV_W
    vld1.32     {d0[], d1[]}, [lr]!
    vld1.32     {d2[], d3[]}, [lr]!
    vld1.32     {d4[], d5[]}, [lr]!
    vld1.32     {d28[], d29[]}, [lr]!
    vmov        q15, q14
    vld1.8      {d6}, [lr]
    ldr         lr, [r12, #LV_ANY]
    ldr         r6, [r12, #LV_LE]
    ldr         r7, [r12, #LV_ALPHA]
    ldr         r5, [r12, #LV_N]
    cmp         r6, #0
    ldr         r4, [r12, #LV_MK]
    ldm         r12, {r0, r1, r2, r3}
    bne         20f
    LVROW       vcgt.u32
20: LVROW       vcge.u32
9:  ldr         r12, [sp], #4
    str         lr, [r12, #LV_ANY]
    str         r5, [r12, #LV_N]
    str         r4, [r12, #LV_MK]
    stm         r12, {r0, r1, r2, r3}
    mov         r0, r5
    pop         {r4, r5, r6, r7, r8, r9, pc}
    .size f3d_level_row, .-f3d_level_row

/* void fog_row_split(u32 *dst, const u32 *src, const u32 *depths, const struct fog_k *): fog.h, a row of 512 pixels, 16 at once. fog_row_same: without
 * taking the even and the odd columns apart (dst is src) */
/* fog: 8 weights out of 8 depths, and 8 pixels with it. The pieces use registers of their own, so that the scheduler can put one between the
   instructions of another. */
.macro FOGW x, w, a, b, qb
    vqshl.s16   \x, \x, q15
    vshrn.i16   \w, \x, #8
    vbic.i16    \x, #0xfc00               /* (between two weights of the table) */
    vshr.u8     \w, \w, #2
    vtbl.8      \a, {d0-d3}, \w
    vtbl.8      \b, {d4-d7}, \w
    vshll.s8    \qb, \b, #5
    vqdmulh.s16 \qb, \qb, \x
    vmovn.i16   \b, \qb
    vadd.i8     \w, \a, \b
.endm
.macro FOGCH c, f, t, qt, w
    vsub.i8     \t, \c, \f
    vmull.s8    \qt, \t, \w
    vshrn.i16   \t, \qt, #7
    vadd.i16    \c, \c, \t                /* (in pairs of pixels, as DraStic does: the carry of the first goes into the second) */
.endm
.macro FOGC w, split
    vld4.8      {d16, d17, d18, d19}, [r1]!
    vceq.i8     d22, \w, d12
    vneg.s8     \w, \w
    vcgt.u8     d23, d19, d12            /* only where the polygon has fog */
    vadd.i8     \w, \w, d22
    vand        d19, d19, d12
    vand        \w, \w, d23
    FOGCH       d16, d8, d22, q11, \w
    FOGCH       d17, d9, d24, q12, \w
    FOGCH       d18, d10, d26, q13, \w
    FOGCH       d19, d11, d22, q11, \w
    vadd.i8     d26, d13, d15
    vadd.i8     d27, d14, d15
    vtbl.8      d22, {d16-d19}, d13
  .if \split
    vtbl.8      d23, {d16-d19}, d14
    vtbl.8      d24, {d16-d19}, d26
    vtbl.8      d25, {d16-d19}, d27
    vst1.32     {d22-d23}, [r0]!
    vst1.32     {d24-d25}, [r4]!
  .else
    vtbl.8      d24, {d16-d19}, d14
    vtbl.8      d23, {d16-d19}, d26
    vtbl.8      d25, {d16-d19}, d27
    vst1.32     {d22-d25}, [r0]!
  .endif
.endm
    .global fog_row_split
    .hidden fog_row_split
    .type fog_row_split, %function
    .p2align 4
fog_row_split:
    push        {r4, r5, r6, r7}
    vpush       {d8-d15}
    sub         sp, sp, #8
    vldm        r3!, {d0-d15}
    vldm        r3!, {d28-d31}
    ldr         r5, [r3]                /* the nearest weight is 0 */
    add         r4, r0, #1024
    mov         r12, #512
1:  vld1.32     {d16-d19}, [r2]!
    pld         [r2, #96]
    vld1.32     {d20-d23}, [r2]!
    pld         [r1, #128]
    vshrn.i32   d16, q8, #9
    vshrn.i32   d17, q9, #9
    vshrn.i32   d18, q10, #9
    vshrn.i32   d19, q11, #9
    vbic.i16    q8, #0x8000
    vbic.i16    q9, #0x8000
    vqsub.u16   q8, q8, q14
    vqsub.u16   q9, q9, q14
    vorr        q10, q8, q9
    vorr        d20, d20, d21
    vst1.64     {d20}, [sp :64]
    cmp         r5, #0
    ldrd        r6, r7, [sp]
    beq         2f
    orrs        r6, r6, r7
    beq         3f
2:
    FOGW        q8, d20, d26, d22, q11
    FOGW        q9, d21, d27, d24, q12
    FOGC        d20, 1
    FOGC        d21, 1
    subs        r12, r12, #16
    bne         1b
    b           9f
3:  vld2.32     {d16-d19}, [r1]!         /* (a row goes to two, the even columns and the odd ones) */
    vld2.32     {d20-d23}, [r1]!
    vbic.i32    q8, #0x80000000
    vbic.i32    q9, #0x80000000
    vbic.i32    q10, #0x80000000
    vbic.i32    q11, #0x80000000
    vst1.32     {d16-d17}, [r0]!
    vst1.32     {d20-d21}, [r0]!
    vst1.32     {d18-d19}, [r4]!
    vst1.32     {d22-d23}, [r4]!
    subs        r12, r12, #16
    bne         1b
9:  add         sp, sp, #8
    vpop        {d8-d15}
    pop         {r4, r5, r6, r7}
    bx          lr
    .size fog_row_split, .-fog_row_split
    .global fog_row_same
    .hidden fog_row_same
    .type fog_row_same, %function
    .p2align 4
fog_row_same:
    push        {r4, r5, r6, r7}
    vpush       {d8-d15}
    sub         sp, sp, #8
    vldm        r3!, {d0-d15}
    vldm        r3!, {d28-d31}
    ldr         r5, [r3]                /* the nearest weight is 0 */
    add         r4, r0, #1024
    mov         r12, #512
1:  vld1.32     {d16-d19}, [r2]!
    pld         [r2, #96]
    vld1.32     {d20-d23}, [r2]!
    pld         [r1, #128]
    vshrn.i32   d16, q8, #9
    vshrn.i32   d17, q9, #9
    vshrn.i32   d18, q10, #9
    vshrn.i32   d19, q11, #9
    vbic.i16    q8, #0x8000
    vbic.i16    q9, #0x8000
    vqsub.u16   q8, q8, q14
    vqsub.u16   q9, q9, q14
    vldm        r1, {d20-d27}
    vorr        q10, q10, q11
    vorr        q12, q12, q13
    vorr        q11, q8, q9
    vorr        q10, q10, q12
    vorr        d22, d22, d23
    vorr        d20, d20, d21
    vst1.64     {d22}, [sp :64]
    ldrd        r6, r7, [sp]
    vst1.64     {d20}, [sp :64]
    cmp         r5, #0
    orreq       r6, r6, #1
    orrs        r6, r6, r7
    ldrd        r6, r7, [sp]
    beq         3f                      /* nothing beyond where the fog begins */
    orr         r6, r6, r7
    tst         r6, #0x80000000
    beq         4f                      /* no polygon with fog */
2:
    FOGW        q8, d20, d26, d22, q11
    FOGW        q9, d21, d27, d24, q12
    FOGC        d20, 0
    FOGC        d21, 0
    subs        r12, r12, #16
    bne         1b
    b           9f
3:  orr         r6, r6, r7
    tst         r6, #0x80000000
    beq         4f
    vldm        r1, {d16-d23}
    vbic.i32    q8, #0x80000000
    vbic.i32    q9, #0x80000000
    vbic.i32    q10, #0x80000000
    vbic.i32    q11, #0x80000000
    vstm        r0, {d16-d23}
4:  add         r1, r1, #64
    add         r0, r0, #64
    subs        r12, r12, #16
    bne         1b
9:  add         sp, sp, #8
    vpop        {d8-d15}
    pop         {r4, r5, r6, r7}
    bx          lr
    .size fog_row_same, .-fog_row_same
    .section .note.GNU-stack,"",%progbits
