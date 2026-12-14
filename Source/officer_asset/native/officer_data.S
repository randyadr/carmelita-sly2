.section .rodata.officer_asset,"a",@progbits
.balign 16
.global officer_asset_blob
.hidden officer_asset_blob
officer_asset_blob:
.incbin "officer_asset.bin"
.section .note.GNU-stack,"",@progbits
