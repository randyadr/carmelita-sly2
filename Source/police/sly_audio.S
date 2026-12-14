.section .rodata
.balign 16
.global sly_audio_blob,sly_audio_end
.hidden sly_audio_blob,sly_audio_end
sly_audio_blob:
.incbin "sly_audio_bank.bin"
sly_audio_end:
.section .note.GNU-stack,"",@progbits
