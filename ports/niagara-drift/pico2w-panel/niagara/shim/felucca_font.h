/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* Instead of tools/gen_font.py's fonts: the FM-1's colour screen is never drawn here (app.c), so its drawing code
 * only has to compile. The compiler drops it, and these with it. */
#pragma once
#include <stdint.h>
#define FONT_PAD 1
static const felucca_font_t FONT_XS, FONT_S, FONT_B, FONT_L, FONT_N1, FONT_N2, FONT_U1, FONT_U2, FONT_U3, FONT_H22,
    FONT_T22, FONT_T20, FONT_T18, FONT_Q17;
#define FONT_XS_BASE 0
#define FONT_S_BASE 0
#define FONT_B_BASE 0
#define FONT_L_BASE 0
#define FONT_N1_BASE 0
#define FONT_N2_BASE 0
#define FONT_U1_BASE 0
#define FONT_U2_BASE 0
#define FONT_U3_BASE 0
#define FONT_H22_BASE 0
#define FONT_T22_BASE 0
#define FONT_T20_BASE 0
#define FONT_T18_BASE 0
#define FONT_Q17_BASE 0
