// SPDX-License-Identifier: GPL-3.0-or-later
//
// m1_rom_image.h -- the M1's tables as they lie in the ROM region.
//
// tools/rom_region/make_rom_uf2.py reads this file (and the structs it uses
// from m1_engine.h and m1_fx.h) to build the same layout, so the two cannot
// drift apart. Plain members only, one per line. Changing anything here means
// bumping M1's "version" in tools/rom_region/layout.json.
#ifndef M1_ROM_IMAGE_H
#define M1_ROM_IMAGE_H

#include <stdint.h>

#include "m1_engine/m1_engine.h"

namespace m1rom {

struct RomImage {
    int32_t kSplitCount;
    int32_t kDrumCount;
    m1::Multisound kMultisounds[100];
    m1::Split kSplits[1024];
    m1::DrumSound kDrums[64];
    uint8_t kKernel[32768];
    uint16_t kVdf1k[4096];
    uint16_t kVdf2k[4096];
    int16_t kVdf1t0[4096];
    int16_t kVdf2t0[4096];
    uint16_t kEgRise[256];
    uint16_t kEgFall[256];
    uint16_t kVelCurve[256];
    uint16_t kMgFreq[100];
    uint16_t kMgDelay[100];
    uint16_t kMgIntP[100];
    uint16_t kMgIntF[100];
    uint16_t kPitchS[153];
    uint16_t kPitchF[128];
    uint16_t kPanReg[14];
    uint16_t kPan101[101];
    uint16_t kDelayStart[100];
    m1::FxTables kFx;
    uint8_t kPrograms[14300];
    uint8_t kCombis[12400];
    uint8_t kKits[840];
    uint8_t kGlobal[21];
    int8_t kScale[12];
    char kMultisoundNames[100][24];
    char kDrumNames[44][12];
};

}  // namespace m1rom

#endif  // M1_ROM_IMAGE_H
