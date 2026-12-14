SECTIONS {
 . = 0x4b02000;
 .patch : { *(.text*) *(.rodata*) *(.data*) *(.bss*) *(COMMON) BYTE(0) }
 /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
}
INCLUDE native_symbols.ld
INCLUDE hair_symbols.ld
INCLUDE triangle.ld
INCLUDE ui.ld
INCLUDE motion_symbols.ld
INCLUDE aim_target_symbols.ld

INCLUDE moves_symbols.ld
INCLUDE player_jet_symbols.ld
INCLUDE officer_audio.ld

INCLUDE original_moves.ld

INCLUDE original_sly.ld
INCLUDE sly_fx_symbols.ld

INCLUDE sly_collision.ld
INCLUDE magnet_symbols.ld
INCLUDE carm_voice.ld
INCLUDE hair_shadow_symbols.ld
INCLUDE intro.ld
INCLUDE magnet_menu.ld
