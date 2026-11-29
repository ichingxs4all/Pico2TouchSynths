/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* fm1-base's store, on the ESP32-S3's NVS: one blob per object. */
#include <Arduino.h>
#include <Preferences.h>
#include "plat.h"

static void key(uint32_t obj, char *k) { snprintf(k, 8, "obj%u", (unsigned)obj); }

extern "C" int plat_store_load(uint32_t obj, void *dst, uint32_t max)
{
    Preferences p;
    char k[8];
    size_t n;
    if (!p.begin("amb1", true))
        return -1;                               /* nothing saved yet */
    key(obj, k);
    n = p.getBytesLength(k);
    if (n == 0 || n > max) {
        p.end();
        return -1;
    }
    n = p.getBytes(k, dst, max);
    p.end();
    return (int)n;
}

extern "C" int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    static uint8_t check[1024];                  /* sizeof (project_t) is ~550 */
    Preferences p;
    char k[8];
    int ok;
    if (!p.begin("amb1", false))
        return -1;
    key(obj, k);
    ok = p.putBytes(k, src, len) == len;
    if (ok && len <= sizeof check)
        ok = p.getBytes(k, check, sizeof check) == len && memcmp(check, src, len) == 0;
    p.end();
    return ok ? 0 : -1;
}
