.section .rodata
.balign 16
.global mg84_blob
.hidden mg84_blob
mg84_blob:
.incbin "magnet_animations.bin"
.global mg84_blob_end
.hidden mg84_blob_end
mg84_blob_end:
.section .note.GNU-stack,"",@progbits
