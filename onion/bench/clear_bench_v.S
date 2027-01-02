.syntax unified
.arch armv7-a
.arch_extension mp
.fpu neon-vfpv4
.arm
.text
.macro H n
.global \n
.type \n,%function
.align 6
\n:
.endm
H cA
 vdup.32 q0,r1
 vdup.32 q1,r1
1: vst1.32 {d0-d3},[r0:128]!
 vst1.32 {d0-d3},[r0:128]!
 subs r2,r2,#16
 bgt 1b
 bx lr
H cB
 vdup.32 q0,r1
 vdup.32 q1,r1
1: vst1.32 {d0-d3},[r0:256]!
 subs r2,r2,#32
 vst1.32 {d0-d3},[r0:256]!
 vst1.32 {d0-d3},[r0:256]!
 vst1.32 {d0-d3},[r0:256]!
 bgt 1b
 bx lr
H cC
 vdup.32 q8,r1
 vdup.32 q9,r1
 vdup.32 q10,r1
 vdup.32 q11,r1
 vdup.32 q12,r1
 vdup.32 q13,r1
 vdup.32 q14,r1
 vdup.32 q15,r1
1: vstmia r0!,{d16-d31}
 subs r2,r2,#32
 bgt 1b
 bx lr
H cD
 push {r4-r10,lr}
 mov r3,r1
 mov r4,r1
 mov r5,r1
 mov r6,r1
 mov r7,r1
 mov r8,r1
 mov r9,r1
1: stmia r0!,{r1,r3-r9}
 subs r2,r2,#32
 stmia r0!,{r1,r3-r9}
 stmia r0!,{r1,r3-r9}
 stmia r0!,{r1,r3-r9}
 bgt 1b
 pop {r4-r10,pc}
H cE
 push {r4,r5}
 mov r4,r1
 mov r5,r1
1: strd r4,r5,[r0]
 strd r4,r5,[r0,#8]
 strd r4,r5,[r0,#16]
 strd r4,r5,[r0,#24]
 strd r4,r5,[r0,#32]
 strd r4,r5,[r0,#40]
 strd r4,r5,[r0,#48]
 strd r4,r5,[r0,#56]
 add r0,r0,#64
 subs r2,r2,#16
 bgt 1b
 pop {r4,r5}
 bx lr
H cF
 vdup.32 q0,r1
 vdup.32 q1,r1
1: pldw [r0,#256]
 vst1.32 {d0-d3},[r0:128]!
 vst1.32 {d0-d3},[r0:128]!
 subs r2,r2,#16
 bgt 1b
 bx lr
.section .note.GNU-stack,"",%progbits
