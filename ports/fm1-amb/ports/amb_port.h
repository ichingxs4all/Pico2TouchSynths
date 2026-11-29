/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* Between a port's audio and its control (control.h): the volume the render plays at, and how busy it is. */
#pragma once
#include <stdint.h>

extern volatile uint32_t amb_gain_q12;           /* Q12: 4096 is the FM-1's MASTER all the way up */
extern volatile uint32_t amb_load_pct, amb_peak_pct;   /* the render's share of a block's time: average, peak */
