/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The store: a few 4 KB sectors of the Pico's flash, in the region the build sets aside for a file system
 * (build.sh: flash=4194304_65536, 64 KB at the end of the flash; no file system is put there). Each sector holds one
 * object: a header (magic, length, a checksum) and its bytes. Read straight from the flash (XIP); written with the
 * SDK's erase and program, core 1 (the audio) held still meanwhile, as the core's EEPROM does. A write stops the
 * sound for ~50 ms, so the programs are saved when asked and the settings once nothing sounds. */
#include <Arduino.h>
#include "hardware/flash.h"
#include "store.h"

extern "C" uint8_t _FS_start, _FS_end;

#define MAGIC 0x31533850u                        /* "P8S1" */
typedef struct { uint32_t magic, len, sum, rsvd; } hdr_t;

static uint32_t sum_of(const uint8_t *p, uint32_t n)
{
    uint32_t s = 0x811C9DC5u;                    /* FNV-1a */
    while (n--)
        s = (s ^ *p++) * 16777619u;
    return s;
}

static const uint8_t *sector(uint32_t sec)
{
    uintptr_t a = (uintptr_t)&_FS_start;         /* (laundered: the linker's symbol is the start of a region, */
    __asm__("" : "+r"(a));                       /* not a one-byte object) */
    return (const uint8_t *)a + sec * FLASH_SECTOR_SIZE;
}

extern "C" int store_load(uint32_t sec, void *dst, uint32_t max)
{
    const uint8_t *s = sector(sec);
    hdr_t h;
    if (s + FLASH_SECTOR_SIZE > &_FS_end)
        return -1;
    memcpy(&h, s, sizeof h);
    if (h.magic != MAGIC || h.len == 0 || h.len > FLASH_SECTOR_SIZE - sizeof h || h.len > max ||
        sum_of(s + sizeof h, h.len) != h.sum)
        return -1;                               /* nothing saved (an erased flash reads 0xFF) */
    memcpy(dst, s + sizeof h, h.len);
    return (int)h.len;
}

extern "C" int store_save(uint32_t sec, const void *src, uint32_t len)
{
    static uint8_t page[FLASH_SECTOR_SIZE] __attribute__((aligned(4)));
    const uint8_t *s = sector(sec);
    uint32_t off = (uint32_t)(s - (const uint8_t *)XIP_BASE), n;
    hdr_t h = {MAGIC, len, sum_of((const uint8_t *)src, len), 0};
    if (s + FLASH_SECTOR_SIZE > &_FS_end || len > FLASH_SECTOR_SIZE - sizeof h)
        return -1;
    memset(page, 0xFF, sizeof page);
    memcpy(page, &h, sizeof h);
    memcpy(page + sizeof h, src, len);
    n = (sizeof h + len + FLASH_PAGE_SIZE - 1u) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE;
    noInterrupts();
    rp2040.idleOtherCore();
    flash_range_erase(off, FLASH_SECTOR_SIZE);
    flash_range_program(off, page, n);
    rp2040.resumeOtherCore();
    interrupts();
    return memcmp(s, page, sizeof h + len) ? -1 : 0;   /* read back, as the FM-1's store is */
}
