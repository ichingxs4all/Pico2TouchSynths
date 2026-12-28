// SPDX-License-Identifier: GPL-3.0-or-later

// region_stub.h -- the ROM region of the store test: a pointer to an image that
// make_stand_ins.py wrote, where the firmware has a fixed flash address.
#pragma once
#include <cstdint>
extern const uint8_t* g_rom_region;
#define PICOFACE_ROM_BASE    g_rom_region
#define PICOFACE_ROM_SIZE    0xC0000u
#define PICOFACE_ROM_ID      "D5"
#define PICOFACE_ROM_VERSION 1u
#define PICOFACE_ROM_VARIANT 0u
