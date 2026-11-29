/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The audio: a task on its own core renders the engine a block at a time and hands it to the I2S DAC.
 * The FM-1 renders in its audio interrupt; here the task blocks on the DMA, which paces it the same way.
 * The engine's commands queue is single-producer: only the Arduino loop posts to it (ports/control.h). */
#include <Arduino.h>
#include "driver/i2s_std.h"
#include "esp_cpu.h"
#include "audio.h"
#include "amb_port.h"
#include "config.h"

extern "C" {
#include "app.h"
}

static i2s_chan_handle_t tx;

static void audio_task(void *)
{
    static int32_t buf[2 * APP_BLOCK];
    const uint32_t budget = (uint32_t)((uint64_t)getCpuFrequencyMhz() * 1000000u * APP_BLOCK / 44100u);
    uint32_t acc = 0, peak = 0, n = 0;
    for (;;) {
        uint32_t t0 = esp_cpu_get_cycle_count(), dt, i;
        size_t wrote;
        en_render(buf, APP_BLOCK, amb_gain_q12);
        dt = esp_cpu_get_cycle_count() - t0;
        for (i = 0; i < 2 * APP_BLOCK; i++) {   /* 24 bits, left-justified in the 32-bit slot */
            int32_t s = buf[i];
            s = s > 8388607 ? 8388607 : s < -8388608 ? -8388608 : s;
            buf[i] = (int32_t)((uint32_t)s << 8);
        }
        i2s_channel_write(tx, buf, sizeof buf, &wrote, portMAX_DELAY);
        acc += dt;
        if (dt > peak)
            peak = dt;
        if (++n == 172u) {                      /* about once a second */
            amb_load_pct = (uint32_t)((uint64_t)acc * 100u / ((uint64_t)budget * n));
            amb_peak_pct = (uint32_t)((uint64_t)peak * 100u / budget);
            acc = peak = n = 0;
        }
    }
}

void audio_begin(void)
{
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    cc.dma_desc_num = 8;                        /* 8 x 256 frames: 46 ms, enough to ride out an NVS write */
    cc.dma_frame_num = APP_BLOCK;
    cc.auto_clear = true;                       /* an underrun plays silence, not the last block again */
    ESP_ERROR_CHECK(i2s_new_channel(&cc, &tx, NULL));

    i2s_std_config_t sc = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = AMB_I2S_MCK < 0 ? I2S_GPIO_UNUSED : (gpio_num_t)AMB_I2S_MCK,
            .bclk = (gpio_num_t)AMB_I2S_BCK,
            .ws = (gpio_num_t)AMB_I2S_WS,
            .dout = (gpio_num_t)AMB_I2S_DOUT,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {false, false, false},
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx, &sc));
    ESP_ERROR_CHECK(i2s_channel_enable(tx));
    xTaskCreatePinnedToCore(audio_task, "amb-audio", 8192, NULL, configMAX_PRIORITIES - 2, NULL, AMB_AUDIO_CORE);
}
