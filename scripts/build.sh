#!/usr/bin/env bash
set -e
CC="${CC:-mipsel-rockbox-linux-gnu-gcc}"
mkdir -p build

$CC -O2 -shared -fPIC src/libm5launcher.c -o build/libm5launcher.so -ldl
$CC -O2 src/m5_launcher.c -o build/m5_launcher
$CC -O2 src/m5_calc.c -o build/m5_calc
$CC -O2 src/m5_moon.c -o build/m5_moon -lm
$CC -O2 src/m5_kaoss.c -o build/m5_kaoss -lm
$CC -O2 src/m5_scry.c -o build/m5_scry -lm
$CC -O2 src/m5_scrobble
$CC -O2 src/m5_lockmoon.c -o build/m5_lockmoon -lm.c -o build/m5_scrobble

echo "Built all MIPS binaries in ./build/"
