/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The instrument, unchanged: app/dsp/amb.c (on the include path, from build.sh), at -O2 as on the FM-1.
 * EN_HOST gives it plain static buffers instead of the FM-1's .pool section: all ~290 KB of them fit in the
 * RP2350's 520 KB of SRAM, tape loop included. */
#pragma GCC optimize("O2")
#define EN_HOST 1
#include "amb.c"
