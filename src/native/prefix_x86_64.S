// System V AMD64. SSE2 is in the baseline. All loads can be unaligned.
.text
.p2align 5
#ifdef __APPLE__
.globl _proof_prefix
_proof_prefix:
#else
.globl proof_prefix
.type proof_prefix,@function
proof_prefix:
#endif
    xorl %eax,%eax
    cmpq $64,%rdx
    jb 2f
1:
    movdqu (%rdi,%rax),%xmm0
    movdqu (%rsi,%rax),%xmm1
    movdqu 16(%rdi,%rax),%xmm2
    movdqu 16(%rsi,%rax),%xmm3
    movdqu 32(%rdi,%rax),%xmm4
    movdqu 32(%rsi,%rax),%xmm5
    movdqu 48(%rdi,%rax),%xmm6
    movdqu 48(%rsi,%rax),%xmm7
    pcmpeqb %xmm1,%xmm0
    pcmpeqb %xmm3,%xmm2
    pcmpeqb %xmm5,%xmm4
    pcmpeqb %xmm7,%xmm6
    pand %xmm2,%xmm0
    pand %xmm6,%xmm4
    pand %xmm4,%xmm0
    pmovmskb %xmm0,%ecx
    cmpl $65535,%ecx
    jne 3f
    addq $64,%rax
    subq $64,%rdx
    cmpq $64,%rdx
    jae 1b
2:
    cmpq $16,%rdx
    jb 5f
3:
    movdqu (%rdi,%rax),%xmm0
    movdqu (%rsi,%rax),%xmm1
    pcmpeqb %xmm1,%xmm0
    pmovmskb %xmm0,%ecx
    xorl $65535,%ecx
    jnz 4f
    addq $16,%rax
    subq $16,%rdx
    jmp 2b
4:
    bsfl %ecx,%ecx
    addq %rcx,%rax
    ret
5:
    testq %rdx,%rdx
    jz 7f
6:
    movzbl (%rdi,%rax),%ecx
    cmpb (%rsi,%rax),%cl
    jne 7f
    incq %rax
    decq %rdx
    jnz 6b
7:
    ret
#ifndef __APPLE__
.size proof_prefix,.-proof_prefix
.section .note.GNU-stack,"",@progbits
#endif
