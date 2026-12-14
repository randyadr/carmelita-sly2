.section .rodata
.balign 16
.global os_blob
.hidden os_blob
os_blob:
.incbin "original_sly_combo.bin"
.global os_blob_end
.hidden os_blob_end
os_blob_end:
.section .note.GNU-stack,"",@progbits

.section .rodata
.balign 16
.global jump_data
.hidden jump_data
jump_data:
.incbin "highjump.bin"
