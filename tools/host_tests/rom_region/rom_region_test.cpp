// SPDX-License-Identifier: GPL-3.0-or-later
// The boot check of core/src/rom_region.cpp against images that
// make_rom_uf2.py's own writer produced (make_images.py). argv[1] = directory.
#include "m1_engine/m1_pcm_pack.h"
#include "picoface/rom_region.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace picoface::rom;

static int fails = 0;
static void expect(bool ok, const char* what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++fails;
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::string dir = argv[1];
    std::ifstream f(dir + "/good.bin", std::ios::binary);
    std::vector<uint8_t> img((std::istreambuf_iterator<char>(f)), {});
    const uint32_t n = (uint32_t)img.size();
    if (n < kHeaderSize) return 2;
    const Expect want{"D5", 1, 0, n};

    expect(check(img.data(), want) == Status::Ok, "good image passes");
    uint32_t len = 0, count = 0;
    const uint8_t* s = section(img.data(), "PCM ", &len, &count);
    expect(s == img.data() + 0x1000 && len == 70000 && count == 0, "PCM section");
    bool same = s != nullptr;
    for (uint32_t i = 0; same && i < len; ++i) same = s[i] == (uint8_t)(i * 7 + (i >> 8));
    expect(same, "PCM contents");
    s = section(img.data(), "PTCH", &len, &count);
    expect(s && ((s - img.data()) % 16) == 0 && len == 3 * 448 && count == 3, "PTCH section");
    s = section(img.data(), "NONE", &len, &count);
    expect(!s && len == 0 && count == 0, "absent section");

    expect(check(img.data(), {"CM", 1, 0, n}) == Status::OtherSynth, "other instrument");
    expect(check(img.data(), {"D", 1, 0, n}) == Status::OtherSynth, "prefix of the id");
    expect(check(img.data(), {"D5", 2, 0, n}) == Status::OtherLayout, "other layout version");
    expect(check(img.data(), {"D5", 1, 1, n}) == Status::OtherVariant, "other variant");
    expect(check(img.data(), {"D5", 1, 0, n - 1}) == Status::Damaged, "larger than its region");

    // Any overwritten byte, header padding and checksum included. 8..11 and
    // 12..19 are reported by name, the magic as missing.
    bool all = true;
    for (uint32_t at = 20; at < n; at += (at < 4200 ? 1 : 257)) {
        img[at] ^= 0x40;
        all = all && check(img.data(), want) == Status::Damaged;
        img[at] ^= 0x40;
    }
    expect(all, "every flipped byte is caught");

    std::vector<uint8_t> blank(n, 0xFF), zero(n, 0);
    expect(check(blank.data(), want) == Status::Missing, "erased flash");
    expect(check(zero.data(), want) == Status::Missing, "zeroed flash");
    // Another firmware written over the end of the region.
    std::vector<uint8_t> cut = img;
    memset(cut.data() + n - 4096, 0xFF, 4096);
    expect(check(cut.data(), want) == Status::Damaged, "tail overwritten");

    // A header whose checksum is right but whose section points outside.
    std::ifstream g(dir + "/outside.bin", std::ios::binary);
    std::vector<uint8_t> out((std::istreambuf_iterator<char>(g)), {});
    expect(!out.empty() && check(out.data(), {"D5", 1, 0, (uint32_t)out.size()}) == Status::Damaged,
           "section outside the image");

    for (int i = 1; i <= (int)Status::Damaged; ++i) {
        const char* t = statusText((Status)i);
        expect(t && strlen(t) <= 25, t ? t : "status text");
    }
    expect(statusText(Status::Ok) == nullptr, "no text for Ok");
    // The M1 packing, read in pieces of every length from every offset.
    {
        auto file = [&](const char* name) {
            std::ifstream s2(dir + "/" + name, std::ios::binary);
            return std::vector<uint8_t>((std::istreambuf_iterator<char>(s2)), {});
        };
        const std::vector<uint8_t> raw = file("m1_raw.bin"), d = file("m1_dir.bin"), p = file("m1_dat.bin");
        std::vector<int16_t> want16(raw.size() / 2 + 300, 0), got(300);
        memcpy(want16.data(), raw.data(), raw.size());
        m1::PackedPcm pk;
        pk.open(d.data(), p.data());
        bool eq = pk.samples == raw.size() / 2;
        for (int len2 : {1, 8, 63, 64, 65, 136, 200})
            for (uint32_t at = 0; eq && at < pk.samples + 64; ++at) {
                pk.read((int32_t)at, len2, got.data());
                eq = memcmp(got.data(), &want16[at], 2 * len2) == 0;
            }
        expect(eq, "M1 packing is lossless at every offset");
        pk.read(-2, 4, got.data());
        expect(got[0] == 0 && got[1] == 0 && got[2] == want16[0], "before the start reads 0");
    }
    return fails ? 1 : 0;
}
