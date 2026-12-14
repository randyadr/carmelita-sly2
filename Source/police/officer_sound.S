.section .rodata.officer_sound,"a",@progbits
.balign 16
.global officer_sound_blob
.hidden officer_sound_blob
officer_sound_blob:
.incbin "officer_sound.bin"
.global officer_sound_end
.hidden officer_sound_end
officer_sound_end:
.section .note.GNU-stack,"",@progbits
