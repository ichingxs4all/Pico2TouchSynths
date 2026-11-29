// SPDX-License-Identifier: GPL-3.0-or-later

// rom_region.h - ROM data that lives beside the firmware instead of inside it.
//
// An instrument that plays from a synthesizer's ROMs does not link them. It
// reads them from a reserved flash region that is written once, from its own
// .uf2, built by tools/rom_region/make_rom_uf2.py out of the owner's ROM files.
// The firmware carries no ROM data and can be distributed.
//
// The region starts with one header sector, then the sections:
//
//   0    "PICOROM1"
//   8    instrument id, 4 characters, zero padded ("D5")
//   12   u32 layout version    (tools/rom_region/layout.json)
//   16   u32 variant           (RD: model, JV: bank set; otherwise 0)
//   20   u32 total length, header included
//   24   u32 CRC-32 over everything before and after this field
//   28   u32 number of sections
//   32   per section: char tag[4], u32 offset, u32 length, u32 count
//
// Little endian throughout. Data whose place is fixed is not looked up at run
// time: cmake/PicoFaceRomRegion.cmake gives it an absolute linker symbol, so
// the engines address it exactly as they addressed the linked-in blob.
#ifndef PICOFACE_ROM_REGION_H
#define PICOFACE_ROM_REGION_H

#include <stddef.h>
#include <stdint.h>

namespace picoface {
namespace rom {

enum class Status : uint8_t {
    Ok,
    Missing,       // no header: never flashed, or overwritten by another image
    OtherSynth,    // a ROM image, but another instrument's
    OtherLayout,   // built by an older or newer make_rom_uf2.py
    OtherVariant,  // the other model or bank set
    Damaged,       // header fine, contents are not what was written
};

struct Expect {
    const char* id;       // up to 4 characters
    uint32_t    version;
    uint32_t    variant;
    uint32_t    maxLen;   // size of the region
};

constexpr uint32_t kHeaderSize = 4096;

// Checks a region at 'base'. Reads all of it.
Status check(const uint8_t* base, const Expect& want);

// What to print for a status; nullptr for Ok. Fits 25 characters.
const char* statusText(Status s);

// A section of a checked region, nullptr if it has none of that name.
const uint8_t* section(const uint8_t* base, const char tag[4],
                       uint32_t* len = nullptr, uint32_t* count = nullptr);

#ifdef PICOFACE_ROM_BASE
// This firmware's own region.
inline const uint8_t* regionBase() {
    return reinterpret_cast<const uint8_t*>(PICOFACE_ROM_BASE);
}
inline Status checkRegion() {
    return check(regionBase(), {PICOFACE_ROM_ID, PICOFACE_ROM_VERSION,
                                PICOFACE_ROM_VARIANT, PICOFACE_ROM_SIZE});
}
inline const uint8_t* section(const char tag[4], uint32_t* len = nullptr,
                              uint32_t* count = nullptr) {
    return section(regionBase(), tag, len, count);
}
#endif

}  // namespace rom
}  // namespace picoface

#endif  // PICOFACE_ROM_REGION_H
