#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Michel Gutlich
# The port's checks on this computer (macOS or Linux): the panel against a simulated board, and the engine's samples
# against the FM-1's. Screenshots (.pgm) and everything built go to OUT (default: pico2w-panel/build/test).
set -e
cd "$(dirname "$0")/.."
OUT="${OUT:-build/test}"
SRC=../firmware/src
command -v xcrun >/dev/null && export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
CC="${CC:-cc}" CXX="${CXX:-c++}"
SAN="${SAN--fsanitize=address,undefined -fno-sanitize=shift}"
I="-Itest/stub -Iniagara -Iniagara/shim -I$SRC -I$SRC/dsp"
F="-g -O1 -ffp-contract=off -Wno-unused-function"
mkdir -p "$OUT"
# (Mach-O has other section names: the RAM sections are left out here)
$CC $F $SAN -D"section(x)=unused" $I -c niagara/app.c -o "$OUT/app.o"
$CC $F $SAN -D"section(x)=unused" $I -c niagara/engine.c -o "$OUT/engine.o"
$CC $F -c niagara/screen.c -o "$OUT/screen.o"
$CXX -std=c++17 $F $SAN $I test/panel_test.cpp "$OUT/app.o" "$OUT/engine.o" "$OUT/screen.o" -o "$OUT/panel_test" -lm
"$OUT/panel_test" "$OUT"
$CC $F $I -D"section(x)=unused" test/same_test.c niagara/engine.c -o "$OUT/same_port" -lm
$CC $F -DOM_HOST -I$SRC/dsp test/same_test.c $SRC/dsp/drone.c -o "$OUT/same_fm1" -lm
"$OUT/same_port" >"$OUT/a.raw"; "$OUT/same_fm1" >"$OUT/b.raw"
cmp "$OUT/a.raw" "$OUT/b.raw" && echo "engine: the same samples as the FM-1's ($(wc -c <"$OUT/a.raw") bytes)"
rm -f "$OUT/a.raw" "$OUT/b.raw"
