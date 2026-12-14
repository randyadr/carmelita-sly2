.section .rodata.magnet_asset,"a",@progbits
.balign 16
.global magnet_asset_blob
.hidden magnet_asset_blob
magnet_asset_blob:
.incbin "magnet_asset.bin"
.section .note.GNU-stack,"",@progbits
