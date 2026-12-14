.section .rodata
.balign 16
.global mv_murray_blob
.hidden mv_murray_blob
mv_murray_blob:
.incbin "original_murray_shake.bin"
.global mv_murray_blob_end
.hidden mv_murray_blob_end
mv_murray_blob_end:
.section .note.GNU-stack,"",@progbits
