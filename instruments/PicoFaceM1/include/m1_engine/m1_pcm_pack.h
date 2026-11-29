// SPDX-License-Identifier: GPL-3.0-or-later
//
// m1_pcm_pack.h -- the M1's PCM, losslessly packed, for a 4 MB board.
//
// Blocks of 64 samples, each decodable on its own. tools/rom_region/m1_pack.py
// writes them; per block it takes the smallest of three predictors (none, the
// previous sample, a straight line through the last two), drops the low zero
// bits the block has in common, and stores the residuals at one bit width.
//
//   directory  u32 count of samples, u32 blocks, then per block 8 bytes:
//                u32  bits 0-18 payload offset / 8, 19-23 width,
//                     24-27 shift, 28-29 predictor
//                s16  sample before the block, >> shift
//                s16  the one before that, >> shift
//   payload    64 * width bits per block, least significant first
#ifndef M1_PCM_PACK_H
#define M1_PCM_PACK_H

#include <stdint.h>
#include <string.h>

#if defined(TARGET_RP2350) || defined(PICO_BUILD)
// In RAM: the decoder's own code would compete with the PCM for the XIP cache.
// Each function its own section: the compiler refuses to share one between an
// inline member and an ordinary function.
#define M1_PACK_HOT(x) __attribute__((noinline, section(".time_critical.m1_" #x)))
#else
#define M1_PACK_HOT(x)
#endif

namespace m1 {

struct PackedPcm {
    static constexpr int kBlock = 64;
    uint32_t       samples = 0;
    const uint8_t* dir = nullptr;
    const uint8_t* data = nullptr;

    void open(const uint8_t* directory, const uint8_t* payload) {
        memcpy(&samples, directory, 4);
        dir = directory + 8;
        data = payload;
    }

    // Samples at..at+n-1; outside the PCM they read as 0.
    M1_PACK_HOT(read) void read(int32_t at, int n, int16_t* out) const {
        int16_t tmp[kBlock];
        while (n > 0) {
            if (at < 0 || (uint32_t)at >= samples) { *out++ = 0; ++at; --n; continue; }
            const int first = at & (kBlock - 1);
            const int take = n < kBlock - first ? n : kBlock - first;
            decode((uint32_t)at / kBlock, first + take, tmp);
            for (int i = 0; i < take; ++i) out[i] = tmp[first + i];
            out += take; at += take; n -= take;
        }
    }

private:
    __attribute__((always_inline)) void decode(uint32_t block, int n, int16_t* out) const {
        const uint8_t* d = dir + 8 * block;
        uint32_t h;
        int16_t seed[2];
        memcpy(&h, d, 4);
        memcpy(seed, d + 4, 4);
        const uint8_t* p = data + 8 * (h & 0x7FFFF);
        const uint32_t w = (h >> 19) & 31, shift = (h >> 24) & 15, mode = (h >> 28) & 3;
        int32_t p1 = seed[0], p2 = seed[1];
        const uint32_t drop = 32 - w;
        uint32_t bit = 0;
        for (int i = 0; i < n; ++i, bit += w) {
            int32_t r = 0;
            if (w) {
                uint32_t x;                     // 25 bits or more from any bit on
                memcpy(&x, p + (bit >> 3), 4);
                r = (int32_t)((x >> (bit & 7)) << drop) >> drop;
            }
            if (mode == 1) r += p1;
            else if (mode == 2) r += 2 * p1 - p2;
            p2 = p1; p1 = r;
            out[i] = (int16_t)(uint16_t)((uint32_t)r << shift);
        }
    }
};

}  // namespace m1

#endif  // M1_PCM_PACK_H
