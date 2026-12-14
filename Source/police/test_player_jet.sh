#!/bin/sh
set -eu
cd "$(dirname "$0")"
gcc -O2 -fno-strict-aliasing -I../hair/asset_work/src -Wno-misleading-indentation test_player_jet.c -o test_player_jet
./test_player_jet
gcc -O1 -g -fno-strict-aliasing -I../hair/asset_work/src -fsanitize=address,undefined -fno-omit-frame-pointer test_player_jet.c -o test_player_jet_san
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./test_player_jet_san
