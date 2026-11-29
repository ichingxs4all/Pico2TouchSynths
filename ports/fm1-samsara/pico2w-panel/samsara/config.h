/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* SAMSARA on a Pico 2 W panel: an SSD1306 screen, two knobs, a button and sixteen touch pads. The wiring and a few
 * choices. Change these, or override them from a build (DEFINES="-D..." pico2w-panel/build.sh). */
#pragma once

/* I2S DAC (PCM5102A and the like). The Pico's I2S runs on a PIO, and its LRCK is always the pin after BCK. */
#ifndef SAM_I2S_BCK
#define SAM_I2S_BCK 20                   /* GP20: bit clock; LRCK is GP21 */
#endif
#ifndef SAM_I2S_DOUT
#define SAM_I2S_DOUT 22                  /* GP22: data */
#endif

/* TRS MIDI on UART0 (Serial1). -1 leaves a side off. */
#ifndef SAM_MIDI_TX
#define SAM_MIDI_TX 16                   /* GP16: MIDI out */
#endif
#ifndef SAM_MIDI_RX
#define SAM_MIDI_RX 17                   /* GP17: MIDI in */
#endif
#ifndef SAM_MIDI_UART
#define SAM_MIDI_UART Serial1
#endif

/* the screen: a 128 x 64 SSD1306 on I2C1 */
#ifndef SAM_OLED_SDA
#define SAM_OLED_SDA 18                  /* GP18 */
#endif
#ifndef SAM_OLED_SCL
#define SAM_OLED_SCL 19                  /* GP19 */
#endif
#ifndef SAM_OLED_WIRE
#define SAM_OLED_WIRE Wire1              /* I2C1 (GP18 / 19); Wire for I2C0 */
#endif
#ifndef SAM_OLED_ADDR
#define SAM_OLED_ADDR 0x3C               /* 0x3D on some boards */
#endif
#ifndef SAM_OLED_HZ
#define SAM_OLED_HZ 400000u              /* most modules take 1000000 too */
#endif
#ifndef SAM_OLED_FLIP
#define SAM_OLED_FLIP 1                  /* turned 180 degrees, as this panel mounts it; 0: the module's usual way up */
#endif

/* the controls */
#ifndef SAM_BUTTON
#define SAM_BUTTON 28                    /* GP28: the middle button, to GND (a pull-up inside) */
#endif
#ifndef SAM_KNOB_L
#define SAM_KNOB_L 26                    /* GP26 (ADC0): the left knob, a potentiometer */
#endif
#ifndef SAM_KNOB_R
#define SAM_KNOB_R 27                    /* GP27 (ADC1): the right knob */
#endif
#ifndef SAM_KNOB_INVERT
#define SAM_KNOB_INVERT 0                /* 1 if turning right makes values go down */
#endif
/* the knobs' smoothing: conversions averaged for each reading; how slowly the reading follows small changes
 * (a low-pass, 1/N of the way each 2 ms: higher is calmer but slower to settle); and the dead band, in steps of
 * 1024, that a reading has to leave before the knob counts as turned */
#ifndef SAM_KNOB_OVERSAMPLE
#define SAM_KNOB_OVERSAMPLE 8
#endif
#ifndef SAM_KNOB_SMOOTH
#define SAM_KNOB_SMOOTH 8
#endif
#ifndef SAM_KNOB_HYST
#define SAM_KNOB_HYST 4
#endif
/* the button's debounce: it has to read pressed (or released) this many ms more than not before it counts */
#ifndef SAM_DEBOUNCE_MS
#define SAM_DEBOUNCE_MS 25
#endif

/* the touch pads, pad 1 first: each pad on its pin, with a high-value resistor to 3V3 (as on this panel) or to
 * GND; which, is found at boot */
#ifndef SAM_PADS
#define SAM_PADS {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}
#endif
/* the note of pad 1, a pitch class (0 = C); the pads go up in semitones from it */
#ifndef SAM_PAD_FIRST_NOTE
#define SAM_PAD_FIRST_NOTE 0
#endif
/* touch: a pad is touched when it takes this much longer to discharge than at rest: a share of its time at rest
 * (percent), and at least this many steps of SAM_TOUCH_STEP_NS. The console's "touch" shows the times. */
#ifndef SAM_TOUCH_PCT
#define SAM_TOUCH_PCT 30
#endif
#ifndef SAM_TOUCH_MIN
#define SAM_TOUCH_MIN 4
#endif
/* a scan in which more pads than this (and more than half) look touched, or far too quick, is noise: dropped */
#ifndef SAM_TOUCH_MAX_PADS
#define SAM_TOUCH_MAX_PADS 4
#endif
#ifndef SAM_TOUCH_STEP_NS
#define SAM_TOUCH_STEP_NS 250
#endif
#ifndef SAM_TOUCH_STEPS
#define SAM_TOUCH_STEPS 160              /* up to 40 us: a pad slower than that at rest is left out */
#endif

/* holding the button this long, without turning a knob, saves */
#ifndef SAM_HOLD_SAVE_MS
#define SAM_HOLD_SAVE_MS 2000u
#endif

/* MIDI channel SAMSARA listens on: 1..16, 0 = all of them */
#ifndef SAM_MIDI_CHANNEL
#define SAM_MIDI_CHANNEL 0
#endif

/* the volume until the left knob first moves (at boot it is read from the knob) */
#ifndef SAM_VOLUME
#define SAM_VOLUME 100
#endif

/* save by itself this long after the last change, while resting (a flash write stops the audio for a moment) */
#ifndef SAM_AUTOSAVE_MS
#define SAM_AUTOSAVE_MS 4000u
#endif
