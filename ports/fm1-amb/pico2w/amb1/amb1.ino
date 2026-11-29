/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* AMB-1 for the Raspberry Pi Pico 2 W. The sketch is in main.cpp (core 0: MIDI, the console), audio.cpp (core 1:
 * the render and I2S) and storage.cpp; the instrument is app/dsp/amb.c, through engine.c; the control shared with
 * the ESP32-S3 port is ports/control.h. Build with ../build.sh, which puts those on the include path. */
