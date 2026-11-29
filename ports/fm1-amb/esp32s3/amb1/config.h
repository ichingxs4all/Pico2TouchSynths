/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* AMB-1 on the ESP32-S3: the board's wiring and a few choices. Change these to match your board, or override them
 * from a build (-D, as esp32s3/build-n16r8.sh does). */
#pragma once

/* I2S DAC (PCM5102A and the like: tie its SCK to GND, FMT low, XSMT high) */
#ifndef AMB_I2S_BCK
#define AMB_I2S_BCK 5
#endif
#ifndef AMB_I2S_WS
#define AMB_I2S_WS 6                     /* LRCK */
#endif
#ifndef AMB_I2S_DOUT
#define AMB_I2S_DOUT 7                   /* DIN on the DAC */
#endif
#ifndef AMB_I2S_MCK
#define AMB_I2S_MCK -1                   /* a master clock out, for DACs that need one; -1 none */
#endif

/* DIN / TRS MIDI on a UART (an optocoupler on RX, as the MIDI spec draws it); -1 leaves it off */
#ifndef AMB_MIDI_RX
#define AMB_MIDI_RX -1
#endif
#ifndef AMB_MIDI_TX
#define AMB_MIDI_TX -1
#endif
#ifndef AMB_MIDI_UART
#define AMB_MIDI_UART Serial1            /* Serial0 for the board's own TX / RX pins (GPIO 43 / 44) */
#endif

/* MIDI channel AMB-1 listens on: 1..16, 0 = all of them */
#ifndef AMB_MIDI_CHANNEL
#define AMB_MIDI_CHANNEL 0
#endif

/* the volume at boot (CC 7 changes it): 0..127 */
#ifndef AMB_VOLUME
#define AMB_VOLUME 100
#endif

/* save by itself this long after the last change, while resting (a flash write stalls the audio for a
 * moment, so it never saves while the garden plays unless asked to: CC 106 or "save") */
#ifndef AMB_AUTOSAVE_MS
#define AMB_AUTOSAVE_MS 4000u
#endif

/* the audio task's core (the Arduino loop and USB run beside it) */
#ifndef AMB_AUDIO_CORE
#define AMB_AUDIO_CORE 1
#endif
