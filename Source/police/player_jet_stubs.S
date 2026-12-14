.text
.hidden pj_start_stub,pj_duration_stub,pj_horizontal_stub,pj_vertical_stub,pj_anim_stub
.global pj_start_stub,pj_duration_stub,pj_horizontal_stub,pj_vertical_stub,pj_anim_stub
.intel_syntax noprefix
pj_start_stub:
    cmp ebx,12
    jne 1f
    mov rcx,rbp
    call pj_start
    jmp pj_start_return
1:  lea eax,[rbx-0x17]
    cmp eax,0x13
    jmp pj_start_continue

.macro slycheck actor, fail
    mov r10,QWORD PTR [\actor+8]
    test r10,r10
    jz \fail
    mov r10,QWORD PTR [r10+8]
    test r10,r10
    jz \fail
    cmp DWORD PTR [r10],53
    jne \fail
.endm
.p2align 4
pj_duration_stub:
    slycheck r13,1f
    comiss xmm6,DWORD PTR [rip+pj_tune]
    ret
1:  comiss xmm6,DWORD PTR [rip+pj_native_duration]
    ret
.p2align 4
pj_horizontal_stub:
    slycheck rsi,1f
    movss xmm2,DWORD PTR [rip+pj_tune+8]
    ret
1:  movss xmm2,DWORD PTR [rip+pj_native_horizontal]
    ret
.p2align 4
pj_vertical_stub:
    slycheck rsi,1f
    movss xmm3,DWORD PTR [rip+pj_bias]
    subss xmm3,DWORD PTR [rip+pj_tune+4]
    ret
1:  movss xmm3,DWORD PTR [rip+pj_native_vertical]
    ret
.p2align 4
pj_anim_stub:
    mov r10,QWORD PTR [r12+8]
    test r10,r10
    jz 1f
    cmp DWORD PTR [r10],53
    jne 1f
    mov r15,QWORD PTR [rbx+0xc8]
    test r15,r15
    jne 2f
    mov r15,QWORD PTR [rbx+0xa0]
2:  mov ebp,9
    jmp pj_anim_tail
1:  mov rax,QWORD PTR [r12+0x1d8]
    jmp pj_anim_continue
.section .rodata
.p2align 2
pj_bias: .float -500.0
.section .note.GNU-stack,"",@progbits
