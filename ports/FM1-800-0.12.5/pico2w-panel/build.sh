#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Michel Gutlich
# FM1-800 for a Raspberry Pi Pico 2 W panel (a screen, two knobs, a button, sixteen touch pads), with arduino-cli
# and Earle Philhower's arduino-pico core (rp2040:rp2040).
#   pico2w-panel/build.sh                         build: pico2w-panel/build/fm1800.ino.uf2 (drag it onto the RP2350 drive)
#   pico2w-panel/build.sh --upload -p PORT        build and flash
#   FREQ       the clock in MHz (default 250, for headroom; 200 is what Raspberry Pi rates the RP2350 for)
#   FQBN       the whole board string, overriding FREQ (default: Pico 2 W, ARM cores, Adafruit TinyUSB for MIDI, and
#              64 KB of the flash kept for the programs, the settings and the sequence)
#   DEFINES    config.h's settings, overridden: e.g. "-DP8_OLED_ADDR=0x3D -DP8_KNOB_INVERT=1"
set -e
cd "$(dirname "$0")"
ROOT=$(cd .. && pwd)
SRC="$ROOT/firmware/src"
[ -f "$SRC/p800.c" ] || { echo "pico2w-panel/build.sh: no firmware/src/p800.c"; exit 1; }
command -v arduino-cli >/dev/null || { echo "pico2w-panel/build.sh: no arduino-cli (brew install arduino-cli)"; exit 1; }
FREQ="${FREQ:-250}"
FQBN="${FQBN:-rp2040:rp2040:rpipico2w:arch=arm,usbstack=tinyusb,freq=$FREQ,flash=4194304_65536}"
FLAGS="-I$SRC ${DEFINES:-}"
echo "pico2w-panel/build.sh: $FQBN ${DEFINES:-}"
exec arduino-cli compile --fqbn "$FQBN" \
    --build-property "compiler.c.extra_flags=$FLAGS" \
    --build-property "compiler.cpp.extra_flags=$FLAGS" \
    --build-path build/work --output-dir build "$@" fm1800
