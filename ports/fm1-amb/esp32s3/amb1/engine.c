/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The instrument, unchanged: app/dsp/amb.c (on the include path, from build.sh), at -O2 as on the FM-1.
 * EN_HOST gives it plain static buffers instead of the FM-1's .pool section; EN_TAPE_ALLOC takes the tape
 * loop (124 KB) out of them, since the S3's static RAM can't hold all of the engine: it comes from PSRAM
 * when the board has it, else from the internal heap. */
#pragma GCC optimize("O2")
#define EN_HOST 1
#define EN_TAPE_ALLOC 1
#include "esp_heap_caps.h"
#include "amb.c"

void amb_fatal(const char *why);                 /* main.cpp: says so on the console, forever */

void *en_tape_alloc(uint32_t bytes)
{
    void *p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p)
        p = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!p)
        amb_fatal("no room for the tape loop (124 KB): use a board with PSRAM, and PSRAM on in the FQBN");
    return p;
}
