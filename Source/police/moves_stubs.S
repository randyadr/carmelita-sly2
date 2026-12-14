.text
.globl mv_contact_native
.hidden mv_contact_native
mv_contact_native:
 push %r14
 push %r13
 push %r12
 jmp mv_contact_continue

/* The native TEST/JNE at 0x60d616 has live volatile integer and SIMD state.
 * Preserve it around the helper, then take the same two native successors. */
.globl mv_charge_gate
.hidden mv_charge_gate
mv_charge_gate:
 push %rax
 push %rcx
 push %rdx
 push %r8
 push %r9
 push %r10
 push %r11
 sub $0x88,%rsp
 movups %xmm0,0x20(%rsp)
 movups %xmm1,0x30(%rsp)
 movups %xmm2,0x40(%rsp)
 movups %xmm3,0x50(%rsp)
 movups %xmm4,0x60(%rsp)
 movups %xmm5,0x70(%rsp)
 mov %rax,%rdx
 mov %rbx,%rcx
 call mv_keep_charge
 test %al,%al
 jnz .Lkeep
.macro restore
 movups 0x20(%rsp),%xmm0
 movups 0x30(%rsp),%xmm1
 movups 0x40(%rsp),%xmm2
 movups 0x50(%rsp),%xmm3
 movups 0x60(%rsp),%xmm4
 movups 0x70(%rsp),%xmm5
 add $0x88,%rsp
 pop %r11
 pop %r10
 pop %r9
 pop %r8
 pop %rdx
 pop %rcx
 pop %rax
.endm
 restore
 jmp mv_charge_release
.Lkeep:
 restore
 jmp mv_charge_continue
.section .note.GNU-stack,"",@progbits
