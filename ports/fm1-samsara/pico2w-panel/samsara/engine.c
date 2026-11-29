/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The instrument, unchanged: app/dsp/amb.c (on the include path, from build.sh), at -O2 as on the FM-1.
 * PLAT_HOST gives it plain static buffers instead of the FM-1's .pool section (and nothing else: amb.c uses it only
 * for that). EN_HOST is not set: that would build the desktop harness's taps, double-precision energy sums in the
 * render, and its 32 KB wavetable A/B, none of which the instrument plays. The plate, the tape loop, the echo and the
 * choir's tables fit in the RP2350's 520 KB of SRAM. */
#pragma GCC optimize("O2")
#define PLAT_HOST 1
#include "amb.c"
