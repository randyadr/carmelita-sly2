.section .rodata
.balign 16
.global carm_voice_blob,carm_voice_end
.hidden carm_voice_blob,carm_voice_end
carm_voice_blob:
.incbin "carm_voice_bank.bin"
carm_voice_end:
.balign 16
.global carm_voice_pcm,carm_voice_pcm_end
.hidden carm_voice_pcm,carm_voice_pcm_end
carm_voice_pcm:
.incbin "carm_voice_pcm.bin"
carm_voice_pcm_end:
.text
.p2align 4
.global cv_original_file
.hidden cv_original_file
.type cv_original_file,@function
cv_original_file:
 push %r15
 push %r14
 push %r13
 jmp cv_file_resume
.size cv_original_file,.-cv_original_file
.p2align 4
.global cv_original_native
.hidden cv_original_native
.type cv_original_native,@function
cv_original_native:
 push %r13
 push %r12
 push %rbp
 push %rdi
 jmp cv_native_resume
.size cv_original_native,.-cv_original_native
