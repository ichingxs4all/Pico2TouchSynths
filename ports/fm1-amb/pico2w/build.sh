#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Michel Gutlich
# AMB-1 for the Raspberry Pi Pico 2 W, with arduino-cli and Earle Philhower's arduino-pico core (rp2040:rp2040).
#   pico2w/build.sh                         build: pico2w/build/amb1.ino.uf2 (drag it onto the RP2350 drive)
#   pico2w/build.sh --upload -p PORT        build and flash
#   FM1_BASE   fm1-base checkout, for include/fastmath.h (default: base/, the submodule)
#   FREQ       the clock in MHz (default 200, which Raspberry Pi rates the RP2350 for; 250 and 300 also work
#              on most boards, for headroom)
#   FQBN       the whole board string, overriding FREQ (default: Pico 2 W, ARM cores, Adafruit TinyUSB for MIDI)
#   DEFINES    config.h's settings, overridden: e.g. "-DAMB_MIDI_TX=-1 -DAMB_MIDI_RX=-1" (no jack)
set -e
cd "$(dirname "$0")"
ROOT=$(cd .. && pwd)
BASE="${FM1_BASE:-$ROOT/base}"
[ -f "$BASE/include/fastmath.h" ] || {
    echo "pico2w/build.sh: no fm1-base at $BASE (git submodule update --init, or FM1_BASE=/path/to/fm1-base)"
    exit 1
}
command -v arduino-cli >/dev/null || { echo "pico2w/build.sh: no arduino-cli (brew install arduino-cli)"; exit 1; }
FREQ="${FREQ:-200}"
FQBN="${FQBN:-rp2040:rp2040:rpipico2w:arch=arm,usbstack=tinyusb,freq=$FREQ}"
# the shim's plat.h first, so app/app.h finds it before fm1-base's
FLAGS="-I$ROOT/ports/shim -I$ROOT/ports -I$ROOT/app -I$ROOT/app/dsp -I$BASE/include ${DEFINES:-}"
echo "pico2w/build.sh: $FQBN ${DEFINES:-}"
exec arduino-cli compile --fqbn "$FQBN" \
    --build-property "compiler.c.extra_flags=$FLAGS" \
    --build-property "compiler.cpp.extra_flags=$FLAGS" \
    --build-path build/work --output-dir build "$@" amb1
