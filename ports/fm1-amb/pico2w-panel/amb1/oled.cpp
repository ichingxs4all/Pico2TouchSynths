/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The SSD1306, over I2C: the framebuffer (screen.c) a page (8 rows) at a time, and only the pages that changed,
 * so a pass of the main loop never waits on the bus for more than one (about 3 ms at 400 kHz). */
#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "screen.h"
#include "oled.h"

static uint8_t sent[sizeof scr_fb];              /* what the screen shows */
static uint8_t stale;                            /* bit p: page p differs from what was sent */
static bool ok;

static void cmds(const uint8_t *c, size_t n)
{
    AMB_OLED_WIRE.beginTransmission(AMB_OLED_ADDR);
    AMB_OLED_WIRE.write((uint8_t)0x00);          /* a run of commands */
    AMB_OLED_WIRE.write(c, n);
    AMB_OLED_WIRE.endTransmission();
}

bool oled_begin(void)
{
    static const uint8_t INIT[] = {
        0xAE,                                    /* off */
        0xD5, 0x80,                              /* clock */
        0xA8, 0x3F,                              /* 64 rows */
        0xD3, 0x00, 0x40,                        /* no offset, start at row 0 */
        0x8D, 0x14,                              /* the charge pump on */
        0x20, 0x00,                              /* horizontal addressing */
#if AMB_OLED_FLIP
        0xA0, 0xC0,
#else
        0xA1, 0xC8,                              /* columns and rows mirrored: the module's usual way up */
#endif
        0xDA, 0x12,                              /* COM pins */
        0x81, 0xCF,                              /* contrast */
        0xD9, 0xF1, 0xDB, 0x40,                  /* precharge, VCOMH */
        0xA4, 0xA6, 0x2E,                        /* from RAM, not inverted, no scrolling */
        0xAF,                                    /* on */
    };
    AMB_OLED_WIRE.setSDA(AMB_OLED_SDA);
    AMB_OLED_WIRE.setSCL(AMB_OLED_SCL);
    AMB_OLED_WIRE.begin();
    AMB_OLED_WIRE.setClock(AMB_OLED_HZ);
    AMB_OLED_WIRE.beginTransmission(AMB_OLED_ADDR);
    ok = AMB_OLED_WIRE.endTransmission() == 0;   /* is anyone there */
    cmds(INIT, sizeof INIT);
    for (unsigned i = 0; i < sizeof sent; i++)
        sent[i] = 0xFF;                          /* unknown: every page goes out once */
    stale = 0xFF;
    return ok;
}

bool oled_present(void) { return ok; }

void oled_mark(void)                             /* a new frame is in scr_fb: which pages changed */
{
    for (int p = 0; p < 8; p++)
        for (int x = 0; x < SCR_W; x++)
            if (scr_fb[p * SCR_W + x] != sent[p * SCR_W + x]) {
                stale |= (uint8_t)(1u << p);
                break;
            }
}

bool oled_busy(void) { return stale != 0; }

void oled_send_one(void)                         /* the next changed page, if any */
{
    int p;
    if (!stale)
        return;
    for (p = 0; !(stale >> p & 1u); p++) {
    }
    stale &= (uint8_t)~(1u << p);
    const uint8_t at[] = {0x21, 0, SCR_W - 1, 0x22, (uint8_t)p, (uint8_t)p};
    cmds(at, sizeof at);
    AMB_OLED_WIRE.beginTransmission(AMB_OLED_ADDR);
    AMB_OLED_WIRE.write((uint8_t)0x40);          /* data */
    AMB_OLED_WIRE.write(&scr_fb[p * SCR_W], SCR_W);
    AMB_OLED_WIRE.endTransmission();
    for (int x = 0; x < SCR_W; x++)
        sent[p * SCR_W + x] = scr_fb[p * SCR_W + x];
}
