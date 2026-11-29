/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The FM-1's storage (firmware/src/storage.c: objects kept twice, torn-write safe) on the Pico's flash, in the region
 * the build sets aside for a file system (build.sh: flash=4194304_131072; no file system is put there). Its first
 * 64 KB: two 4 KB sectors an object, each a header (magic, length, a count, a checksum) and its bytes. A save goes
 * into the older one, so a power cut during it leaves the other. The last 64 KB stay as they are: FM1-800's
 * programs live there on the same board.
 * A write stops core 1 (the audio) for ~50 ms; the app dips the sound out first (ui.c save_ask). */
#include <Arduino.h>
#include "hardware/flash.h"
#include "nd_app.h"

extern "C" uint8_t _FS_start, _FS_end;

#define MAGIC 0x3152444Eu                        /* "NDR1" */
typedef struct { uint32_t magic, len, seq, sum; } hdr_t;

static uint32_t sum_of(const uint8_t *p, uint32_t n, uint32_t seq)
{
    uint32_t s = 0x811C9DC5u ^ seq;              /* FNV-1a */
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

static bool valid(uint32_t sec, hdr_t *h)
{
    const uint8_t *s = sector(sec);
    if (s + FLASH_SECTOR_SIZE > &_FS_end)
        return false;
    memcpy(h, s, sizeof *h);
    return h->magic == MAGIC && h->len && h->len <= PLAT_STORE_MAX && sum_of(s + sizeof *h, h->len, h->seq) == h->sum;
}

static int newest(uint32_t obj, hdr_t *h)         /* its newer good sector, or -1: never saved */
{
    hdr_t a, b;
    bool va = valid(obj * 2u, &a), vb = valid(obj * 2u + 1u, &b);
    if (!va && !vb)
        return -1;
    if (va && (!vb || (int32_t)(a.seq - b.seq) > 0)) {
        *h = a;
        return (int)(obj * 2u);
    }
    *h = b;
    return (int)(obj * 2u + 1u);
}

extern "C" int plat_store_load(uint32_t obj, void *dst, uint32_t max)
{
    hdr_t h;
    int s = obj < OBJ_NOBJ ? newest(obj, &h) : -1;
    if (s < 0 || h.len > max)
        return -1;
    memcpy(dst, sector((uint32_t)s) + sizeof h, h.len);
    return (int)h.len;
}

extern "C" int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    static uint8_t page[FLASH_SECTOR_SIZE] __attribute__((aligned(4)));
    hdr_t h = {MAGIC, len, 1, 0}, was;
    uint32_t sec, off, n;
    int s;
    if (obj >= OBJ_NOBJ || !len || len > PLAT_STORE_MAX)
        return -1;
    s = newest(obj, &was);
    sec = s < 0 ? obj * 2u : (uint32_t)s ^ 1u;
    if (sector(sec) + FLASH_SECTOR_SIZE > &_FS_end)
        return -1;
    if (s >= 0)
        h.seq = was.seq + 1u;
    h.sum = sum_of((const uint8_t *)src, len, h.seq);
    memset(page, 0xFF, sizeof page);
    memcpy(page, &h, sizeof h);
    memcpy(page + sizeof h, src, len);
    n = (sizeof h + len + FLASH_PAGE_SIZE - 1u) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE;
    off = (uint32_t)(sector(sec) - (const uint8_t *)XIP_BASE);
    noInterrupts();
    rp2040.idleOtherCore();
    flash_range_erase(off, FLASH_SECTOR_SIZE);
    flash_range_program(off, page, n);
    rp2040.resumeOtherCore();
    interrupts();
    return memcmp(sector(sec), page, sizeof h + len) ? -1 : 0;   /* read back, as the FM-1's store is */
}
