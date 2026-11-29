/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The 128 x 64 screen: a framebuffer in the SSD1306's layout (8 pages of 128 bytes, bit 0 at the top) and a 5 x 7
 * font (6 pixels a character, 21 to a line). screen.c draws, oled.cpp sends it. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCR_W 128
#define SCR_H 64
extern uint8_t scr_fb[SCR_W * SCR_H / 8];

void scr_clear(void);
void scr_px(int x, int y, int on);
void scr_fill(int x, int y, int w, int h, int on);
void scr_hline(int x, int y, int w, int on);
/* text at x, y (its top), size 1 (5 x 7) or 2 (10 x 14); on 0 draws dark (on a filled box). Returns the x after it. */
int scr_text(int x, int y, const char *s, int size, int on);
int scr_text_w(const char *s, int size);          /* its width, in pixels */

#ifdef __cplusplus
}
#endif
