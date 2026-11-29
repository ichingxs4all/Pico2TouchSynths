/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
#pragma once

bool oled_begin(void);                           /* false: no screen answered (Niagara Drift plays on without it) */
bool oled_present(void);
void oled_mark(void);                            /* scr_fb holds a new frame */
bool oled_busy(void);                            /* pages of it still to send */
void oled_send_one(void);                        /* send one of them */
