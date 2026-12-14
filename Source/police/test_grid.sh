#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
gcc -O2 -fno-builtin -fno-strict-aliasing test_grid.c -lm -o build/test_grid
./build/test_grid
gcc -O1 -g -fno-builtin -fno-strict-aliasing -fsanitize=address,undefined -fno-omit-frame-pointer test_grid.c -lm -o build/test_grid_san
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ./build/test_grid_san

gcc -O2 -fno-builtin test_arc.c grid_arc.c -lm -o build/test_arc
./build/test_arc
