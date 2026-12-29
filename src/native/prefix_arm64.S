// First unequal byte in two readable spans of equal length. Little-endian AArch64.
// x0,x1 are base addresses. x2 counts bytes remaining. x3 tracks the prefix.
.text
.p2align 5
#ifdef __APPLE__
.globl _proof_prefix
_proof_prefix:
#else
.globl proof_prefix
.type proof_prefix,%function
proof_prefix:
#endif
    mov x3, #0
    cmp x2, #64
    b.lo 3f
1:
    ldp q0,q1,[x0]
    ldp q2,q3,[x1]
    ldp q4,q5,[x0,#32]
    ldp q6,q7,[x1,#32]
    eor v0.16b,v0.16b,v2.16b
    eor v1.16b,v1.16b,v3.16b
    eor v4.16b,v4.16b,v6.16b
    eor v5.16b,v5.16b,v7.16b
    orr v0.16b,v0.16b,v1.16b
    orr v4.16b,v4.16b,v5.16b
    orr v0.16b,v0.16b,v4.16b
    umaxv b0,v0.16b
    umov w4,v0.b[0]
    cbnz w4,4f
    add x0,x0,#64
    add x1,x1,#64
    add x3,x3,#64
    sub x2,x2,#64
    cmp x2,#64
    b.hs 1b
3:
    cmp x2,#8
    b.lo 6f
4:
    ldr x4,[x0],#8
    ldr x5,[x1],#8
    eor x4,x4,x5
    cbnz x4,5f
    add x3,x3,#8
    sub x2,x2,#8
    b 3b
5:
    rbit x4,x4
    clz x4,x4
    add x0,x3,x4,lsr #3
    ret
6:
    cbz x2,8f
7:
    ldrb w4,[x0],#1
    ldrb w5,[x1],#1
    cmp w4,w5
    b.ne 8f
    add x3,x3,#1
    subs x2,x2,#1
    b.ne 7b
8:
    mov x0,x3
    ret
#ifndef __APPLE__
.size proof_prefix,.-proof_prefix
.section .note.GNU-stack,"",%progbits
#endif
