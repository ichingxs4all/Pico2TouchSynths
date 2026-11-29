/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The instrument, unchanged: firmware/src/dsp/drone.c (on the include path, from build.sh). OM_HOST gives it plain
 * static buffers instead of the FM-1's .pool section, and nothing else.
 *
 * As on the FM-1 (OM_RAM_CODE), the hot loops run from RAM: here a block's whole render, its drones and its effects,
 * so the 16 KB flash cache, which core 0 shares, never holds them up. Declaring the functions and the delay's
 * kernel first gives them their section without touching the source. */
#pragma GCC diagnostic ignored "-Wunused-function"
#define OM_HOST 1
#include "drone.h"
#define ND_RAM(name) __attribute__((section(".time_critical.nd_" name)))
static void render_group(int g, uint32_t n) ND_RAM("grp") __attribute__((noinline, flatten));
static void fx_run(float *l, float *r, uint32_t n) ND_RAM("fx") __attribute__((noinline, flatten));
static void rv_block(uint32_t nt, float dt) ND_RAM("rv") __attribute__((noinline, flatten));
void dr_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12) ND_RAM("render");
static const float dly_k[128 + 1][8] __attribute__((section(".data.nd_dly_k")));
#include "drone.c"
