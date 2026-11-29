/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* FM1-800 on a Pico 2 W panel: an SSD1306 screen, two knobs, a button and sixteen touch pads. The wiring and a few
 * choices. Change these, or override them from a build (DEFINES="-D..." pico2w-panel/build.sh). The board is the
 * one AMB-1 and SAMSARA run on, wired the same. */
#pragma once

/* I2S DAC (PCM5102A and the like). The Pico's I2S runs on a PIO, and its LRCK is always the pin after BCK. */
#ifndef P8_I2S_BCK
#define P8_I2S_BCK 20                    /* GP20: bit clock; LRCK is GP21 */
#endif
#ifndef P8_I2S_DOUT
#define P8_I2S_DOUT 22                   /* GP22: data */
#endif

/* TRS MIDI on UART0 (Serial1). -1 leaves a side off. */
#ifndef P8_MIDI_TX
#define P8_MIDI_TX 16                    /* GP16: MIDI out */
#endif
#ifndef P8_MIDI_RX
#define P8_MIDI_RX 17                    /* GP17: MIDI in */
#endif
#ifndef P8_MIDI_UART
#define P8_MIDI_UART Serial1
#endif

/* the screen: a 128 x 64 SSD1306 on I2C1 */
#ifndef P8_OLED_SDA
#define P8_OLED_SDA 18                   /* GP18 */
#endif
#ifndef P8_OLED_SCL
#define P8_OLED_SCL 19                   /* GP19 */
#endif
#ifndef P8_OLED_WIRE
#define P8_OLED_WIRE Wire1               /* I2C1 (GP18 / 19); Wire for I2C0 */
#endif
#ifndef P8_OLED_ADDR
#define P8_OLED_ADDR 0x3C                /* 0x3D on some boards */
#endif
#ifndef P8_OLED_HZ
#define P8_OLED_HZ 400000u               /* most modules take 1000000 too */
#endif
#ifndef P8_OLED_FLIP
#define P8_OLED_FLIP 1                   /* turned 180 degrees, as this panel mounts it; 0: the module's usual way up */
#endif

/* the controls */
#ifndef P8_BUTTON
#define P8_BUTTON 28                     /* GP28: the middle button, to GND (a pull-up inside) */
#endif
#ifndef P8_KNOB_L
#define P8_KNOB_L 26                     /* GP26 (ADC0): the left knob, a potentiometer */
#endif
#ifndef P8_KNOB_R
#define P8_KNOB_R 27                     /* GP27 (ADC1): the right knob */
#endif
#ifndef P8_KNOB_INVERT
#define P8_KNOB_INVERT 0                 /* 1 if turning right makes values go down */
#endif
/* the knobs' smoothing (as AMB-1's and SAMSARA's panels): conversions averaged for each reading; how slowly the
 * reading follows small changes; and the dead band, in steps of 1024, a reading has to leave before it counts */
#ifndef P8_KNOB_OVERSAMPLE
#define P8_KNOB_OVERSAMPLE 8
#endif
#ifndef P8_KNOB_SMOOTH
#define P8_KNOB_SMOOTH 8
#endif
#ifndef P8_KNOB_HYST
#define P8_KNOB_HYST 4
#endif
/* the button's debounce: it has to read pressed (or released) this many ms more than not before it counts */
#ifndef P8_DEBOUNCE_MS
#define P8_DEBOUNCE_MS 25
#endif

/* the touch pads, pad 1 first: each pad on its pin, with a high-value resistor to 3V3 (as on this panel) or to
 * GND; which, is found at boot */
#ifndef P8_PADS
#define P8_PADS {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}
#endif
/* the note of pad 1 at octave 0, a MIDI note (48 = C3); the pads go up in semitones from it, C3 .. D#4 */
#ifndef P8_PAD_FIRST_NOTE
#define P8_PAD_FIRST_NOTE 48
#endif
/* touch: a pad is touched when it takes this much longer to settle than at rest: a share of its time at rest
 * (percent), and at least this many steps of P8_TOUCH_STEP_NS. The console's "touch" shows the times. */
#ifndef P8_TOUCH_PCT
#define P8_TOUCH_PCT 30
#endif
#ifndef P8_TOUCH_MIN
#define P8_TOUCH_MIN 4
#endif
/* a scan in which more pads than this (and more than half) look touched is noise: dropped. It is also the most
 * pads a chord can have */
#ifndef P8_TOUCH_MAX_PADS
#define P8_TOUCH_MAX_PADS 4
#endif
#ifndef P8_TOUCH_STEP_NS
#define P8_TOUCH_STEP_NS 250
#endif
/* touch velocity: the pads sense no pressure, only how much finger there is, so a note's velocity is how far past
 * the threshold its pad already is when the touch is confirmed (the larger of the two confirming scans). A fast,
 * flat strike covers the pad at once and reads high; a slow or grazing touch is still near the threshold. Just past
 * it is P8_TOUCH_VEL_MIN; this much slower than at rest (percent) or more is 127, on a square-root curve.
 * P8_TOUCH_VELOCITY 0: every pad at 100, as before. The console's "touch" shows each pad's last velocity */
#ifndef P8_TOUCH_VELOCITY
#define P8_TOUCH_VELOCITY 1
#endif
#ifndef P8_TOUCH_VEL_PCT
#define P8_TOUCH_VEL_PCT 80
#endif
#ifndef P8_TOUCH_VEL_MIN
#define P8_TOUCH_VEL_MIN 20
#endif
/* how much of a note's level its velocity takes, from the pads or MIDI in, in percent (0..100): the level is
 * 1 - depth (1 - (v / 127)^2), so at 88 the softest note is 18 dB under full. 0: no velocity, as the original (it still
 * goes out on MIDI). The sequencer stores none: its notes play in full */
#ifndef P8_VEL_DEPTH
#define P8_VEL_DEPTH 88
#endif
/* aftertouch: a finger pressed harder covers more of its pad, so the pad slows further after the strike. From where
 * the finger settled (the first 150 ms), this much slower (percent of the time at rest) is 127; less than
 * P8_TOUCH_AT_DEAD is nothing. P8_TOUCH_AT 0: none */
#ifndef P8_TOUCH_AT
#define P8_TOUCH_AT 1
#endif
#ifndef P8_TOUCH_AT_PCT
#define P8_TOUCH_AT_PCT 40
#endif
#ifndef P8_TOUCH_AT_DEAD
#define P8_TOUCH_AT_DEAD 6
#endif
#ifndef P8_TOUCH_STEPS
#define P8_TOUCH_STEPS 160               /* up to 40 us: a pad slower than that at rest is left out */
#endif

/* holding the button this long, touching and turning nothing, saves the program */
#ifndef P8_HOLD_SAVE_MS
#define P8_HOLD_SAVE_MS 2000u
#endif

/* the global settings (tuning, the effects' settings, MIDI, the tempo, the program last chosen) save by themselves
 * this long after the last change, once nothing sounds (a flash write stops the audio for a moment) */
#ifndef P8_AUTOSAVE_MS
#define P8_AUTOSAVE_MS 3000u
#endif
