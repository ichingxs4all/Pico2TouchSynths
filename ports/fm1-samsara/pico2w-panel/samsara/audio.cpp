/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The audio, on core 1 (the core's setup1 / loop1): the engine a block at a time, to the I2S DAC on a PIO.
 * The FM-1 renders in its audio interrupt; here core 1 does nothing else, and the I2S buffers pace it.
 * The engine's commands queue is single-producer: only core 0's loop posts to it (ports/control.h). */
#include <Arduino.h>
#include <I2S.h>
#include "config.h"
#include "sam_port.h"

extern "C" {
#include "app.h"
}

volatile uint8_t sam_ready;                      /* core 0 sets it once the engine and the project are up */

static I2S i2s(OUTPUT);

void setup1()
{
    while (!sam_ready)
        delay(1);
    i2s.setBCLK(SAM_I2S_BCK);                    /* LRCK: the next pin */
    i2s.setDATA(SAM_I2S_DOUT);
    i2s.setBitsPerSample(32);
    i2s.setBuffers(8, 2 * APP_BLOCK);            /* 8 x 256 frames: 46 ms, to ride out a moment's stall */
    if (!i2s.begin(44100))
        for (;;)
            delay(1000);
}

void loop1()
{
    static int32_t buf[2 * APP_BLOCK];
    static uint32_t acc, peak, n, smooth;        /* smooth: the load x 16, a low-pass over ~16 blocks */
    const uint32_t budget = (uint32_t)(1000000ull * APP_BLOCK / 44100u);   /* microseconds a block */
    uint32_t t0 = time_us_32(), dt, i;
    const uint8_t *p = (const uint8_t *)buf;
    size_t left = sizeof buf;

    en_render(buf, APP_BLOCK, sam_gain_q12);
    dt = time_us_32() - t0;
    for (i = 0; i < 2 * APP_BLOCK; i++) {       /* 24 bits, left-justified in the 32-bit slot */
        int32_t s = buf[i];
        s = s > 8388607 ? 8388607 : s < -8388608 ? -8388608 : s;
        buf[i] = (int32_t)((uint32_t)s << 8);
    }
    while (left) {                               /* as much as the buffers take, until it all went */
        size_t w = i2s.write(p, left);
        p += w;
        left -= w;
    }
    if (dt * 10u > budget * 9u)                  /* over 90 % of its time: the guard sheds a step (amb.h) */
        en_overload();
    {
        uint32_t pct = dt * 100u / budget;
        smooth += pct - smooth / 16u;
        sam_now_pct = smooth / 16u;
        if (pct > sam_peak_ever)
            sam_peak_ever = pct;
    }
    acc += dt;
    if (dt > peak)
        peak = dt;
    if (++n == 172u) {                           /* about once a second */
        sam_load_pct = acc * 100u / (budget * n);
        sam_peak_pct = peak * 100u / budget;
        acc = peak = n = 0;
    }
}
