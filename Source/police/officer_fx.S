.section .rodata.officer_fx,"a",@progbits
.balign 16
.global officer_fx_blob
.hidden officer_fx_blob
officer_fx_blob:
.incbin "officer_fx.bin"
.section .note.GNU-stack,"",@progbits
