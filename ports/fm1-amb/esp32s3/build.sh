#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Michel Gutlich
# AMB-1 for the ESP32-S3, with arduino-cli and the esp32 core (3.x).
#   esp32s3/build.sh                        build: esp32s3/build/generic/amb1.ino.bin (and .merged.bin)
#   esp32s3/build.sh --upload -p PORT       build and flash
#   esp32s3/build-n16r8.sh                  the N16R8 board, MIDI on its TX / RX pins (it sets the three below)
#   FM1_BASE   fm1-base checkout, for include/fastmath.h (default: base/, the submodule)
#   FQBN       the board (default: a generic ESP32-S3 with octal PSRAM, N8R8 / N16R8; USB-OTG with CDC, so it
#              is USB MIDI and a serial port at once). Quad PSRAM (N8R2, N4R2): PSRAM=enabled
#   DEFINES    config.h's settings, overridden: e.g. "-DAMB_MIDI_RX=18 -DAMB_MIDI_TX=17"
#   VARIANT    the build's name: its files go to esp32s3/build/VARIANT/ (default: generic)
set -e
cd "$(dirname "$0")"
ROOT=$(cd .. && pwd)
BASE="${FM1_BASE:-$ROOT/base}"
[ -f "$BASE/include/fastmath.h" ] || {
    echo "esp32s3/build.sh: no fm1-base at $BASE (git submodule update --init, or FM1_BASE=/path/to/fm1-base)"
    exit 1
}
command -v arduino-cli >/dev/null || { echo "esp32s3/build.sh: no arduino-cli (brew install arduino-cli)"; exit 1; }
FQBN="${FQBN:-esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,CPUFreq=240,PSRAM=opi}"
VARIANT="${VARIANT:-generic}"
# the shim's plat.h first, so app/app.h finds it before fm1-base's
FLAGS="-I$ROOT/ports/shim -I$ROOT/ports -I$ROOT/app -I$ROOT/app/dsp -I$BASE/include ${DEFINES:-}"
echo "esp32s3/build.sh: $VARIANT ($FQBN) ${DEFINES:-}"
# each variant its own build path, so one's objects (other defines) are never reused for another
exec arduino-cli compile --fqbn "$FQBN" \
    --build-property "compiler.c.extra_flags=$FLAGS" \
    --build-property "compiler.cpp.extra_flags=$FLAGS" \
    --build-path "build/$VARIANT/work" --output-dir "build/$VARIANT" "$@" amb1
