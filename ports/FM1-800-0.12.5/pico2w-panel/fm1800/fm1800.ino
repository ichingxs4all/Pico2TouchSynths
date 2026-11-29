/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* FM1-800 for a Raspberry Pi Pico 2 W with a screen, two knobs, a button and sixteen touch pads. The sketch is in
 * main.cpp (core 0: MIDI, the console, the controls: control.h; the panel: panel.h, screen.c, oled.cpp, touch.cpp;
 * the flash: store.cpp), audio.cpp (core 1: the render and I2S) and engine.c, which builds FM1-800's own
 * firmware/src/p800.c, echo800.c and seq800.c. Build with ../build.sh, which puts firmware/src on the include path. */
