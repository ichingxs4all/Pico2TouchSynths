/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* Niagara Drift for a Raspberry Pi Pico 2 W with a screen, two knobs, a button and sixteen touch pads. The sketch is
 * in main.cpp (core 0: MIDI, the console, the panel: panel.h, screen.c, oled.cpp, touch.cpp; the flash: store.cpp),
 * audio.cpp (core 1: the render and I2S), engine.c (firmware/src/dsp/drone.c) and app.c (the FM-1's scenes, gestures,
 * motion loop and clock: firmware/src/app/ui.c, project.c). Build with ../build.sh, which sets the include path. */
