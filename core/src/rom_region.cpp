// SPDX-License-Identifier: GPL-3.0-or-later

#include "picoface/rom_region.h"

#include <string.h>

#ifdef PICO_BUILD
#include "pico.h"
#endif
#ifndef __not_in_flash_func
#define __not_in_flash_func(x) x
#endif

namespace picoface {
namespace rom {

namespace {

uint32_t s_crcTable[256];

void buildTable() {
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        s_crcTable[i] = c;
    }
}

// In RAM: the loop streams megabytes through the XIP cache and would evict
// itself over and over.
uint32_t __not_in_flash_func(crcUpdate)(uint32_t crc, const uint8_t* p, uint32_t n) {
    while (n--) crc = s_crcTable[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return crc;
}

uint32_t le32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

constexpr uint32_t kTable = 32, kEntry = 16;
constexpr uint32_t kMaxSections = (kHeaderSize - kTable) / kEntry;

}  // namespace

Status check(const uint8_t* base, const Expect& want) {
    if (memcmp(base, "PICOROM1", 8) != 0) return Status::Missing;

    char id[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4 && want.id[i]; ++i) id[i] = want.id[i];
    if (memcmp(base + 8, id, 4) != 0) return Status::OtherSynth;
    if (le32(base + 12) != want.version) return Status::OtherLayout;
    if (le32(base + 16) != want.variant) return Status::OtherVariant;

    const uint32_t total = le32(base + 20), nsect = le32(base + 28);
    if (total < kHeaderSize || total > want.maxLen || nsect > kMaxSections)
        return Status::Damaged;

    buildTable();
    uint32_t crc = crcUpdate(0xFFFFFFFFu, base, 24);
    crc = crcUpdate(crc, base + 28, total - 28) ^ 0xFFFFFFFFu;
    if (crc != le32(base + 24)) return Status::Damaged;

    for (uint32_t i = 0; i < nsect; ++i) {
        const uint8_t* e = base + kTable + i * kEntry;
        const uint32_t off = le32(e + 4), len = le32(e + 8);
        if (off < kHeaderSize || off > total || len > total - off) return Status::Damaged;
    }
    return Status::Ok;
}

const char* statusText(Status s) {
    switch (s) {
        case Status::Ok:           return nullptr;
        case Status::Missing:      return "No ROM data in flash";
        case Status::OtherSynth:   return "ROM is for another synth";
        case Status::OtherLayout:  return "ROM image: wrong version";
        case Status::OtherVariant: return "ROM image: wrong model";
        case Status::Damaged:      return "ROM data is damaged";
    }
    return "ROM data unusable";
}

const uint8_t* section(const uint8_t* base, const char tag[4], uint32_t* len, uint32_t* count) {
    const uint32_t nsect = le32(base + 28);
    for (uint32_t i = 0; i < nsect && i < kMaxSections; ++i) {
        const uint8_t* e = base + kTable + i * kEntry;
        if (memcmp(e, tag, 4) != 0) continue;
        if (len) *len = le32(e + 8);
        if (count) *count = le32(e + 12);
        return base + le32(e + 4);
    }
    if (len) *len = 0;
    if (count) *count = 0;
    return nullptr;
}

}  // namespace rom
}  // namespace picoface
