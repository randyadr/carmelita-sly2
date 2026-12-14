.text
/* The two native limb loops retain different current-limb registers. Pass
 * only the verified upper-bone index as an extra argument to the same C ABI.
 * Six original arguments, nonvolatile registers and stack alignment remain.
 */
.globl mm_rope_solve_a
.hidden mm_rope_solve_a
mm_rope_solve_a:
 sub $0x48,%rsp
 movss 0x70(%rsp),%xmm0
 movss %xmm0,0x20(%rsp)
 movss 0x78(%rsp),%xmm0
 movss %xmm0,0x28(%rsp)
 mov 0x70(%rsi),%eax
 mov %eax,0x30(%rsp)
 call mm_rope_solve
 add $0x48,%rsp
 ret
.globl mm_rope_solve_b
.hidden mm_rope_solve_b
mm_rope_solve_b:
 sub $0x48,%rsp
 movss 0x70(%rsp),%xmm0
 movss %xmm0,0x20(%rsp)
 movss 0x78(%rsp),%xmm0
 movss %xmm0,0x28(%rsp)
 mov 0x70(%r12),%eax
 mov %eax,0x30(%rsp)
 call mm_rope_solve
 add $0x48,%rsp
 ret
/* These replace exactly one seven-byte CMP in each native limb path. The
 * original following JE remains in place and consumes only ZF. No register,
 * stack slot or pose state is modified by either gate. */
.globl mm_rope_foot_a
.hidden mm_rope_foot_a
mm_rope_foot_a:
 cmpl $3,0x3d8(%rbx)
 je 1f
 cmpl $4,0x3d8(%rbx)
1: jmp mm_rope_foot_a_resume
.globl mm_rope_foot_b
.hidden mm_rope_foot_b
mm_rope_foot_b:
 cmpl $3,0x3d8(%rbx)
 je 2f
 cmpl $4,0x3d8(%rbx)
2: jmp mm_rope_foot_b_resume
.section .note.GNU-stack,"",@progbits
