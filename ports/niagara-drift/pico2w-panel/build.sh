#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Michel Gutlich
# Niagara Drift for a Raspberry Pi Pico 2 W panel (a screen, two knobs, a button, sixteen touch pads), with arduino-cli
# and Earle Philhower's arduino-pico core (rp2040:rp2040).
#   pico2w-panel/build.sh                         build: pico2w-panel/build/niagara.ino.uf2 (drag it onto the RP2350 drive)
#   pico2w-panel/build.sh --upload -p PORT        build and flash
#   FREQ       the clock in MHz (default 250, for headroom; 200 is what Raspberry Pi rates the RP2350 for)
#   FQBN       the whole board string, overriding FREQ (default: Pico 2 W, ARM cores, Adafruit TinyUSB for MIDI, and
#              128 KB of the flash kept for the scenes and the settings)
#   DEFINES    config.h's settings, overridden: e.g. "-DND_OLED_ADDR=0x3D -DND_KNOB_INVERT=1"
set -e
cd "$(dirname "$0")"
ROOT=$(cd .. && pwd)
SRC="$ROOT/firmware/src"
[ -f "$SRC/dsp/drone.c" ] || { echo "pico2w-panel/build.sh: no firmware/src/dsp/drone.c"; exit 1; }
command -v arduino-cli >/dev/null || { echo "pico2w-panel/build.sh: no arduino-cli (brew install arduino-cli)"; exit 1; }
FREQ="${FREQ:-250}"
FQBN="${FQBN:-rp2040:rp2040:rpipico2w:arch=arm,usbstack=tinyusb,freq=$FREQ,flash=4194304_131072,opt=Optimize2}"
# a path with a space in it would break the -I flags: build through a link without one
case "$ROOT" in
*" "*)
    LINK=$(mktemp -d)
    trap 'rm -rf "$LINK"' EXIT
    ln -s "$ROOT" "$LINK/nd"
    ROOT="$LINK/nd"
    ;;
esac
SRC="$ROOT/firmware/src"
# -ffp-contract=off as everywhere in Niagara Drift: the same sums as the FM-1 and the simulator
# the shim first, so gfx.c finds its stand-in for the fonts
FLAGS="-I$ROOT/pico2w-panel/niagara/shim -I$SRC -I$SRC/dsp -ffp-contract=off ${DEFINES:-}"
arduino-cli compile --fqbn "$FQBN" \
    --build-property "compiler.c.extra_flags=$FLAGS" \
    --build-property "compiler.cpp.extra_flags=$FLAGS" \
    --build-path build/work --output-dir build "$@" niagara
