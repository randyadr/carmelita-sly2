.text
.globl sly_fx_native_event
.hidden sly_fx_native_event
sly_fx_native_event:
 push %r15
 push %r14
 push %r13
 jmp sly_fx_event_continue
.section .note.GNU-stack,"",@progbits
