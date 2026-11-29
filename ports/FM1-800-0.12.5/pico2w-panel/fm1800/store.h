/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
#pragma once
#include <stdint.h>

/* the store's sectors: the programs (32 slots each: A11..A48, A51..A88, B11..B48, B51..B88), the global settings,
 * the sequence */
enum { ST_BANK0, ST_BANK1, ST_BANK2, ST_BANK3, ST_GLOBAL, ST_SEQ, ST_NSEC };

#ifdef __cplusplus
extern "C" {
#endif
int store_load(uint32_t sec, void *dst, uint32_t max);   /* its length, or -1: nothing saved there */
int store_save(uint32_t sec, const void *src, uint32_t len);   /* 0, or -1 */
#ifdef __cplusplus
}
#endif
