/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* SAMSARA for a Raspberry Pi Pico 2 W with a screen, two knobs, a button and sixteen touch pads. The sketch is in
 * main.cpp (core 0: MIDI, the console, the panel: panel.h, screen.c, oled.cpp, touch.cpp), audio.cpp (core 1: the
 * render and I2S) and storage.cpp; the instrument is app/dsp/amb.c, through engine.c; the control shared with the
 * other ports is ports/control.h. Build with ../build.sh, which puts those on the include path. */
