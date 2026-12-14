.section .rodata.officer_bullet,"a",@progbits
.balign 16
.global officer_bullet_blob
.hidden officer_bullet_blob
officer_bullet_blob:
.incbin "officer_bullet.bin"
.section .note.GNU-stack,"",@progbits
