#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Michel Gutlich
# AMB-1 for an ESP32-S3 N16R8 board (16 MB quad flash, 8 MB octal PSRAM: ESP32-S3-DevKitC-1 N16R8 and its clones),
# with DIN / TRS MIDI on the board's own TX and RX pins: UART0, GPIO 43 (TX) and GPIO 44 (RX).
#   esp32s3/build-n16r8.sh                       esp32s3/build/n16r8/amb1.ino.bin
#   esp32s3/build-n16r8.sh --upload -p PORT      build and flash
# The console and USB MIDI stay on the native USB port; UART0 is free for MIDI. Debug output is off, so nothing
# but MIDI leaves the TX pin once AMB-1 is running (the chip's ROM still prints its boot banner there, at 115200
# baud, for a moment after reset).
cd "$(dirname "$0")"
export VARIANT=n16r8
export FQBN="${FQBN:-esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,CPUFreq=240,FlashMode=qio,FlashSize=16M,PSRAM=opi,DebugLevel=none}"
export DEFINES="-DAMB_MIDI_UART=Serial0 -DAMB_MIDI_TX=43 -DAMB_MIDI_RX=44 ${DEFINES:-}"
exec ./build.sh "$@"
