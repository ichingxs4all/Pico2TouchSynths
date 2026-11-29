/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The audio, on core 1 (the core's setup1 / loop1): the instrument a block (128 frames) at a time, to the I2S DAC
 * on a PIO. Core 1 does nothing else; the I2S buffers pace it. It measures each block for the CPU load. */
#include <Arduino.h>
#include <I2S.h>
#include "config.h"
#include "engine.h"

volatile uint8_t p8_ready;                       /* core 0 sets it once the instrument is up */
volatile uint32_t p8_gain_q12;                   /* the volume (the left knob): MASTER, Q12 */

static I2S i2s(OUTPUT);

void setup1()
{
    while (!p8_ready)
        delay(1);
    i2s.setBCLK(P8_I2S_BCK);                     /* LRCK: the next pin */
    i2s.setDATA(P8_I2S_DOUT);
    i2s.setBitsPerSample(32);
    i2s.setBuffers(8, 2 * EN_BLOCK);             /* 8 x 128 frames: 23 ms */
    if (!i2s.begin(EN_FS))
        for (;;)
            delay(1000);
}

void loop1()
{
    static int32_t buf[2 * EN_BLOCK];
    static uint32_t smooth;                      /* the load x 16, a low-pass over ~16 blocks */
    const uint32_t budget = (uint32_t)(1000000ull * EN_BLOCK / EN_FS);   /* microseconds a block */
    uint32_t t0 = time_us_32(), dt, pct, i;
    const uint8_t *p = (const uint8_t *)buf;
    size_t left = sizeof buf;

    en_render(buf, p8_gain_q12);
    dt = time_us_32() - t0;
    for (i = 0; i < 2 * EN_BLOCK; i++)          /* Q15 (the soft knee holds it under 32767), to the top of the slot */
        buf[i] = (int32_t)((uint32_t)buf[i] << 16);
    while (left) {
        size_t w = i2s.write(p, left);
        p += w;
        left -= w;
    }
    pct = dt * 100u / budget;
    smooth += pct - smooth / 16u;
    en_now_pct = smooth / 16u;
    if (pct > en_peak_pct)
        en_peak_pct = pct;
}
