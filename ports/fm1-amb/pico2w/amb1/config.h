/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* AMB-1 on the Pico 2 W: the wiring and a few choices. Change these, or override them from a build
 * (DEFINES="-D..." pico2w/build.sh). */
#pragma once

/* I2S DAC (PCM5102A and the like: tie its SCK to GND, FMT low, XSMT high). The Pico's I2S runs on a PIO, and its
 * LRCK is always the pin after BCK. */
#ifndef AMB_I2S_BCK
#define AMB_I2S_BCK 20                   /* GP20 (pin 26); LRCK is GP21 (pin 27) */
#endif
#ifndef AMB_I2S_DOUT
#define AMB_I2S_DOUT 22                  /* GP22 (pin 29): DIN on the DAC */
#endif

/* DIN / TRS MIDI on UART0 (Serial1): an optocoupler on RX, as the MIDI spec draws it. -1 leaves a side off.
 * RX has a pull-up, so an unwired jack reads as silence. */
#ifndef AMB_MIDI_TX
#define AMB_MIDI_TX 0                    /* GP0 (pin 1) */
#endif
#ifndef AMB_MIDI_RX
#define AMB_MIDI_RX 1                    /* GP1 (pin 2) */
#endif
#ifndef AMB_MIDI_UART
#define AMB_MIDI_UART Serial1            /* UART0 (GP0/1, 12/13, 16/17); Serial2 for UART1 (GP4/5, 8/9) */
#endif

/* MIDI channel AMB-1 listens on: 1..16, 0 = all of them */
#ifndef AMB_MIDI_CHANNEL
#define AMB_MIDI_CHANNEL 0
#endif

/* the volume at boot (CC 7 changes it): 0..127 */
#ifndef AMB_VOLUME
#define AMB_VOLUME 100
#endif

/* save by itself this long after the last change, while resting (a flash write stops both cores for a
 * moment, so it never saves while the garden plays unless asked to: CC 106 or "save") */
#ifndef AMB_AUTOSAVE_MS
#define AMB_AUTOSAVE_MS 4000u
#endif
