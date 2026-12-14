.section .rodata.sly_fx,"a",@progbits
.balign 16
.global sly_fx_blob
.hidden sly_fx_blob
sly_fx_blob:
.incbin "sly_fx.bin"
.section .note.GNU-stack,"",@progbits
