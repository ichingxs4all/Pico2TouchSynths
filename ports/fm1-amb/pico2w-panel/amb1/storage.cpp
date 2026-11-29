/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* fm1-base's store, on the Pico's flash through the core's EEPROM (one 4 KB sector, at the end of the flash):
 * two objects of up to 2 KB, each a header (magic, length) and its bytes. A commit stops core 1 (the audio) while
 * the sector is erased and written, so the project is saved only when asked or while resting. */
#include <Arduino.h>
#include <EEPROM.h>
#include "plat.h"

#define SLOT 2048u
#define NSLOT 2u
#define MAGIC 0x31424D41u                        /* "AMB1" */

static void open_store(void)
{
    static bool open;
    if (!open) {
        EEPROM.begin(SLOT * NSLOT);
        open = true;
    }
}

extern "C" int plat_store_load(uint32_t obj, void *dst, uint32_t max)
{
    uint32_t magic = 0, len = 0, i, at = obj * SLOT;
    if (obj >= NSLOT)
        return -1;
    open_store();
    EEPROM.get(at, magic);
    EEPROM.get(at + 4, len);
    if (magic != MAGIC || len == 0 || len > SLOT - 8 || len > max)
        return -1;                               /* nothing saved yet (an erased flash reads 0xFF) */
    for (i = 0; i < len; i++)
        ((uint8_t *)dst)[i] = EEPROM.read(at + 8 + i);
    return (int)len;
}

extern "C" int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    uint32_t i, at = obj * SLOT, magic = MAGIC;
    if (obj >= NSLOT || len > SLOT - 8)
        return -1;
    open_store();
    EEPROM.put(at, magic);
    EEPROM.put(at + 4, len);
    for (i = 0; i < len; i++)
        EEPROM.write(at + 8 + i, ((const uint8_t *)src)[i]);
    if (!EEPROM.commit())
        return -1;
    for (i = 0; i < len; i++)                    /* verified, as the FM-1's store is */
        if (EEPROM.read(at + 8 + i) != ((const uint8_t *)src)[i])
            return -1;
    return 0;
}
