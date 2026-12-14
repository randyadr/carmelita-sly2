#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
flags="-DBOARD_GRID -O2 -fstack-usage -Werror=stack-usage=2048 -ffreestanding -fno-builtin -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone -maccumulate-outgoing-args -fPIC -fvisibility=hidden -fno-jump-tables -fno-tree-vectorize -fno-tree-slp-vectorize -fno-strict-aliasing"
gcc $flags -Oz -I../hair/renderer_audit -I../hair/asset_work/src -c board.c -o build/board.o
gcc -c board_data.S -o build/board_data.o
gcc $flags -Os -c officers.c -o build/officers.o
gcc $flags -Os -I../hair/asset_work/src -c officer_render.c -o build/officer_render.o
gcc $flags -Os -I../hair/asset_work/src -c officer_fx.c -o build/officer_fx.o
gcc $flags -Os -I../hair/asset_work/src -c player_jet.c -o build/player_jet.o
gcc $flags -Os -I../hair/asset_work/src -c player_jet_render.c -o build/player_jet_render.o
gcc $flags -Os -I../hair/renderer_audit -I../hair/asset_work/src -I../magnet_asset/native -c magnet_model.c -o build/magnet_model.o
gcc $flags -Os -I../hair/renderer_audit -I../hair/asset_work/src -c hair_shadow.c -o build/hair_shadow.o
gcc $flags -Os -I../hair/renderer_audit -I../hair/asset_work/src -I../sly_fx_asset/native -c sly_fx.c -o build/sly_fx.o
for unit in hud_owner hair_save triangle aim_hud grid grid_arc grid_visibility motion moves original_moves original_sly sly_collision officer_audio ob_wave magnet_core magnet_runtime magnet_rig magnet_ui magnet_menu carm_voice sly_audio; do
  sizeopt=""
  case "$unit" in sly_collision|ob_wave|magnet_rig|magnet_ui|grid_visibility|grid_arc|magnet_core|sly_audio|officer_audio|original_moves|player_jet|magnet_runtime|aim_hud|moves|original_sly|motion|grid|triangle|hud_owner|magnet_menu|carm_voice) sizeopt="-Os" ;; esac
  gcc $flags $sizeopt -fno-math-errno -c "$unit.c" -o "build/$unit.o"
done
gcc -c trampolines.S -o build/trampolines.o
gcc -c intro.S -o build/intro.o
gcc -c magnet_menu.S -o build/magnet_menu_stubs.o
gcc -c motion_stubs.S -o build/motion_stubs.o
gcc -c grid_stubs.S -o build/grid_stubs.o
gcc -c moves_stubs.S -o build/moves_stubs.o
gcc -c sly_fx_stubs.S -o build/sly_fx_stubs.o
gcc -c player_jet_stubs.S -o build/player_jet_stubs.o
gcc -c officer_fx.S -o build/officer_fx_data.o
gcc -c officer_sound.S -o build/officer_sound_data.o
gcc -c original_moves_assets.S -o build/original_moves_assets.o
gcc -c original_sly_assets.S -o build/original_sly_assets.o
gcc -c magnet_animations.S -o build/magnet_animations.o
gcc -c carm_voice.S -o build/carm_voice_data.o
gcc -c sly_audio.S -o build/sly_audio_data.o
(cd ../magnet_asset/native && gcc -c magnet_data.S -o ../../police/build/magnet_data.o)
(cd ../sly_fx_asset/native && gcc -c sly_fx_data.S -o ../../police/build/sly_fx_data.o)
(cd ../officer_asset/native && gcc -c officer_data.S -o ../../police/build/officer_data.o)
(cd ../officer_asset/native && gcc -c officer_bullet.S -o ../../police/build/officer_bullet.o)
# All references to module data must be relative to the instruction pointer.
if readelf -rW build/officers.o build/board.o build/board_data.o build/hud_owner.o build/hair_save.o build/triangle.o build/aim_hud.o build/grid.o build/grid_arc.o build/grid_visibility.o build/motion.o build/motion_stubs.o build/grid_stubs.o build/officer_render.o build/officer_fx.o build/moves.o build/original_moves.o build/original_sly.o build/sly_collision.o build/sly_fx.o build/sly_fx_stubs.o build/officer_audio.o build/ob_wave.o build/moves_stubs.o build/player_jet.o build/player_jet_render.o build/player_jet_stubs.o build/trampolines.o build/intro.o build/magnet_core.o build/magnet_runtime.o build/magnet_rig.o build/magnet_ui.o build/magnet_menu.o build/magnet_menu_stubs.o build/magnet_model.o build/carm_voice.o build/sly_audio.o build/hair_shadow.o | grep 'R_X86_64_' | grep -Ev 'R_X86_64_(PC32|PLT32) '; then
  echo "unexpected data relocation" >&2
  exit 1
fi
ld -T build.ld -o build/officers.elf build/officers.o build/board.o build/board_data.o build/hud_owner.o build/hair_save.o build/triangle.o build/aim_hud.o build/grid.o build/grid_arc.o build/grid_visibility.o build/motion.o build/motion_stubs.o build/grid_stubs.o build/officer_render.o build/officer_fx.o build/moves.o build/original_moves.o build/original_sly.o build/sly_collision.o build/sly_fx.o build/sly_fx_stubs.o build/sly_fx_data.o build/officer_audio.o build/ob_wave.o build/moves_stubs.o build/player_jet.o build/player_jet_render.o build/player_jet_stubs.o build/officer_fx_data.o build/officer_sound_data.o build/original_moves_assets.o build/original_sly_assets.o build/trampolines.o build/intro.o build/officer_data.o build/officer_bullet.o build/magnet_core.o build/magnet_runtime.o build/magnet_rig.o build/magnet_ui.o build/magnet_menu.o build/magnet_menu_stubs.o build/magnet_model.o build/magnet_data.o build/magnet_animations.o build/carm_voice.o build/carm_voice_data.o build/sly_audio.o build/sly_audio_data.o build/hair_shadow.o
objcopy -O binary --only-section=.patch build/officers.elf build/officers.bin
nm -n build/officers.elf > build/symbols.txt
readelf -r build/officers.elf
