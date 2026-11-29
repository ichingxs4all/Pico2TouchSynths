// SPDX-License-Identifier: GPL-3.0-or-later
//
// The firmware's stand-in for the m1_rom_tables.h that tools/m1_extract
// generates for the host renderers: the same names, over the ROM region.
// m1_tables is an absolute linker symbol, see instrument.cmake.
#pragma once

#include "m1_rom_image.h"

extern "C" const m1rom::RomImage m1_tables;

namespace m1rom {

inline const auto& kDrumCount = m1_tables.kDrumCount;
inline const auto& kMultisounds = m1_tables.kMultisounds;
inline const auto& kSplits = m1_tables.kSplits;
inline const auto& kDrums = m1_tables.kDrums;
inline const auto& kKernel = m1_tables.kKernel;
inline const auto& kVdf1k = m1_tables.kVdf1k;
inline const auto& kVdf2k = m1_tables.kVdf2k;
inline const auto& kVdf1t0 = m1_tables.kVdf1t0;
inline const auto& kVdf2t0 = m1_tables.kVdf2t0;
inline const auto& kEgRise = m1_tables.kEgRise;
inline const auto& kEgFall = m1_tables.kEgFall;
inline const auto& kVelCurve = m1_tables.kVelCurve;
inline const auto& kMgFreq = m1_tables.kMgFreq;
inline const auto& kMgDelay = m1_tables.kMgDelay;
inline const auto& kMgIntP = m1_tables.kMgIntP;
inline const auto& kMgIntF = m1_tables.kMgIntF;
inline const auto& kPitchS = m1_tables.kPitchS;
inline const auto& kPitchF = m1_tables.kPitchF;
inline const auto& kPanReg = m1_tables.kPanReg;
inline const auto& kPan101 = m1_tables.kPan101;
inline const auto& kDelayStart = m1_tables.kDelayStart;
inline const auto& kFx = m1_tables.kFx;
inline const auto& kPrograms = m1_tables.kPrograms;
inline const auto& kCombis = m1_tables.kCombis;
inline const auto& kKits = m1_tables.kKits;
inline const auto& kGlobal = m1_tables.kGlobal;
inline const auto& kScale = m1_tables.kScale;

// Pointer tables, which cannot lie in the region. Filled by bindNames().
inline const char* kMultisoundNames[100];
inline const char* kDrumNames[44];

inline void bindNames() {
    for (int i = 0; i < 100; ++i) kMultisoundNames[i] = m1_tables.kMultisoundNames[i];
    for (int i = 0; i < 44; ++i) kDrumNames[i] = m1_tables.kDrumNames[i];
}

}  // namespace m1rom
