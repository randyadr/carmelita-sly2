.section .rodata.board,"a",@progbits
.balign 16
.global board_blob
.hidden board_blob
board_blob:
.incbin "board.bin"
.balign 16
.global kh2_blob
.hidden kh2_blob
kh2_blob:
.incbin "kh2_board.bin"
.section .note.GNU-stack,"",@progbits
