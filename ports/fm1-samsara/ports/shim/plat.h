/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The ESP32-S3 port's stand-in for fm1-base's plat.h: just what app.h and project.c use. It comes before
 * base/include on the include path, so app/app.h and app/project.c build unchanged. */
#pragma once
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif
int plat_store_load(uint32_t obj, void *dst, uint32_t max);   /* bytes loaded, < 0 = none */
int plat_store_save(uint32_t obj, const void *src, uint32_t len);   /* 0 = saved and verified */
#ifdef __cplusplus
}
#endif
