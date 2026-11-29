/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* Niagara Drift on a Pico 2 W panel: an SSD1306 screen, two knobs, a button and sixteen touch pads. The wiring and a few
 * choices. Change these, or override them from a build (DEFINES="-D..." pico2w-panel/build.sh). The board is the
 * one AMB-1, SAMSARA and FM1-800 run on, wired the same. */
#pragma once

/* I2S DAC (PCM5102A and the like). The Pico's I2S runs on a PIO, and its LRCK is always the pin after BCK. */
#ifndef ND_I2S_BCK
#define ND_I2S_BCK 20                    /* GP20: bit clock; LRCK is GP21 */
#endif
#ifndef ND_I2S_DOUT
#define ND_I2S_DOUT 22                   /* GP22: data */
#endif

/* TRS MIDI on UART0 (Serial1). -1 leaves a side off. */
#ifndef ND_MIDI_TX
#define ND_MIDI_TX 16                    /* GP16: MIDI out */
#endif
#ifndef ND_MIDI_RX
#define ND_MIDI_RX 17                    /* GP17: MIDI in */
#endif
#ifndef ND_MIDI_UART
#define ND_MIDI_UART Serial1
#endif

/* the screen: a 128 x 64 SSD1306 on I2C1 */
#ifndef ND_OLED_SDA
#define ND_OLED_SDA 18                   /* GP18 */
#endif
#ifndef ND_OLED_SCL
#define ND_OLED_SCL 19                   /* GP19 */
#endif
#ifndef ND_OLED_WIRE
#define ND_OLED_WIRE Wire1               /* I2C1 (GP18 / 19); Wire for I2C0 */
#endif
#ifndef ND_OLED_ADDR
#define ND_OLED_ADDR 0x3C                /* 0x3D on some boards */
#endif
#ifndef ND_OLED_HZ
#define ND_OLED_HZ 400000u               /* most modules take 1000000 too */
#endif
#ifndef ND_OLED_FLIP
#define ND_OLED_FLIP 1                   /* turned 180 degrees, as this panel mounts it; 0: the module's usual way up */
#endif

/* the controls */
#ifndef ND_BUTTON
#define ND_BUTTON 28                     /* GP28: the middle button, to GND (a pull-up inside) */
#endif
#ifndef ND_KNOB_L
#define ND_KNOB_L 26                     /* GP26 (ADC0): the left knob, a potentiometer */
#endif
#ifndef ND_KNOB_R
#define ND_KNOB_R 27                     /* GP27 (ADC1): the right knob */
#endif
#ifndef ND_KNOB_INVERT
#define ND_KNOB_INVERT 0                 /* 1 if turning right makes values go down */
#endif
/* the knobs' smoothing (as AMB-1's and SAMSARA's panels): conversions averaged for each reading; how slowly the
 * reading follows small changes; and the dead band, in steps of 1024, a reading has to leave before it counts */
#ifndef ND_KNOB_OVERSAMPLE
#define ND_KNOB_OVERSAMPLE 8
#endif
#ifndef ND_KNOB_SMOOTH
#define ND_KNOB_SMOOTH 8
#endif
#ifndef ND_KNOB_HYST
#define ND_KNOB_HYST 4
#endif
/* the button's debounce: it has to read pressed (or released) this many ms more than not before it counts */
#ifndef ND_DEBOUNCE_MS
#define ND_DEBOUNCE_MS 25
#endif

/* the touch pads, pad 1 first: each pad on its pin, with a high-value resistor to 3V3 (as on this panel) or to
 * GND; which, is found at boot */
#ifndef ND_PADS
#define ND_PADS {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}
#endif
/* touch: a pad is touched when it takes this much longer to settle than at rest: a share of its time at rest
 * (percent), and at least this many steps of ND_TOUCH_STEP_NS. The console's "touch" shows the times. */
#ifndef ND_TOUCH_PCT
#define ND_TOUCH_PCT 30
#endif
#ifndef ND_TOUCH_MIN
#define ND_TOUCH_MIN 4
#endif
/* a scan in which more pads than this (and more than half) look touched is noise: dropped. It is also the most
 * pads that can be held together */
#ifndef ND_TOUCH_MAX_PADS
#define ND_TOUCH_MAX_PADS 4
#endif
#ifndef ND_TOUCH_STEP_NS
#define ND_TOUCH_STEP_NS 250
#endif
/* touch velocity: the pads sense no pressure, only how much finger there is, so a note's velocity is how far past
 * the threshold its pad already is when the touch is confirmed (the larger of the two confirming scans). A fast,
 * flat strike covers the pad at once and reads high; a slow or grazing touch is still near the threshold. Just past
 * it is ND_TOUCH_VEL_MIN; this much slower than at rest (percent) or more is 127, on a square-root curve.
 * ND_TOUCH_VELOCITY 0: every pad at 100, as before. The console's "touch" shows each pad's last velocity */
#ifndef ND_TOUCH_VELOCITY
#define ND_TOUCH_VELOCITY 1
#endif
#ifndef ND_TOUCH_VEL_PCT
#define ND_TOUCH_VEL_PCT 80
#endif
#ifndef ND_TOUCH_VEL_MIN
#define ND_TOUCH_VEL_MIN 20
#endif
/* aftertouch: a finger pressed harder covers more of its pad, so the pad slows further after the strike. From where
 * the finger settled (the first 150 ms), this much slower (percent of the time at rest) is 127; less than
 * ND_TOUCH_AT_DEAD is nothing. ND_TOUCH_AT 0: none */
#ifndef ND_TOUCH_AT
#define ND_TOUCH_AT 1
#endif
#ifndef ND_TOUCH_AT_PCT
#define ND_TOUCH_AT_PCT 40
#endif
#ifndef ND_TOUCH_AT_DEAD
#define ND_TOUCH_AT_DEAD 6
#endif
#ifndef ND_TOUCH_STEPS
#define ND_TOUCH_STEPS 160               /* up to 40 us: a pad slower than that at rest is left out */
#endif

/* holding the button this long, touching and turning nothing, saves */
#ifndef ND_HOLD_SAVE_MS
#define ND_HOLD_SAVE_MS 2000u
#endif
