/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The audio, on core 1 (the core's setup1 / loop1): the engine a block (256 frames) at a time, to the I2S DAC on a
 * PIO. The FM-1 renders in its audio interrupt; here core 1 does nothing else, and the I2S buffers pace it. The
 * engine's command queue has one producer: core 0's loop. */
#include <Arduino.h>
#include <I2S.h>
#include "config.h"
#include "nd_app.h"

volatile uint8_t nd_ready;                       /* core 0 sets it once the engine and the project are up */
volatile uint32_t nd_now_pct, nd_peak_pct;       /* the render's share of a block's time: smoothed, the most so far */
volatile uint32_t nd_late;                       /* blocks that took longer than they last */

#define BLOCK 256
static I2S i2s(OUTPUT);

void setup1()
{
    while (!nd_ready)
        delay(1);
    i2s.setBCLK(ND_I2S_BCK);                     /* LRCK: the next pin */
    i2s.setDATA(ND_I2S_DOUT);
    i2s.setBitsPerSample(32);
    i2s.setBuffers(8, 2 * BLOCK);                /* 8 x 256 frames: 46 ms, to ride out a moment's stall */
    if (!i2s.begin(44100))
        for (;;)
            delay(1000);
}

void loop1()
{
    static int32_t buf[2 * BLOCK];
    static uint32_t smooth;                      /* the load x 16, a low-pass over ~16 blocks */
    const uint32_t budget = (uint32_t)(1000000ull * BLOCK / 44100u);   /* microseconds a block */
    uint32_t t0 = time_us_32(), dt, pct;
    const uint8_t *p = (const uint8_t *)buf;
    size_t left = sizeof buf;

    dr_render(buf, BLOCK, nd_master);
    dt = time_us_32() - t0;
    for (int i = 0; i < 2 * BLOCK; i++) {        /* 24 bits, left-justified in the 32-bit slot */
        int32_t s = buf[i];
        s = s > 8388607 ? 8388607 : s < -8388608 ? -8388608 : s;
        buf[i] = (int32_t)((uint32_t)s << 8);
    }
    while (left) {                               /* as much as the buffers take, until it all went */
        size_t w = i2s.write(p, left);
        p += w;
        left -= w;
    }
    pct = dt * 100u / budget;
    smooth += pct - smooth / 16u;
    nd_now_pct = smooth / 16u;
    if (pct > nd_peak_pct)
        nd_peak_pct = pct;
    if (dt > budget)
        nd_late = nd_late + 1u;
}
