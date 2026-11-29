# SPDX-License-Identifier: GPL-3.0-or-later
"""Test images for rom_region_test, from synthetic data, plus checks of the
.uf2 container and of the RD and JV builders with made-up ROM files. No real ROMs.
"""
import json
import pathlib
import random
import struct
import sys
import tempfile
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "rom_region"))
import make_rom_uf2 as m  # noqa: E402

out = pathlib.Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)

pcm = bytes((i * 7 + (i >> 8)) & 0xFF for i in range(70000))
img = m.make_image("D5", 1, 0, [("PCM ", pcm, 0, 0x1000),
                                ("PTCH", bytes(3 * 448), 3, None)], 1 << 20)
(out / "good.bin").write_bytes(img)

bad = bytearray(img)
struct.pack_into("<I", bad, 32 + 8, len(img))          # PCM runs past the end
struct.pack_into("<I", bad, 24, zlib.crc32(bytes(bad[28:]), zlib.crc32(bytes(bad[:24]))))
(out / "outside.bin").write_bytes(bad)

# .uf2: back and forth, whole sectors, the absolute family.
uf2 = m.to_uf2(img, 0x10080000)
addr, back = m.from_uf2(uf2)
assert addr == 0x10080000 and back[:len(img)] == img and len(back) % 4096 == 0
assert set(back[len(img):]) <= {0xFF}
assert m.check_image(back)[0] == "D5"

# The size of a region and a section's place are enforced.
for args in ((("X   ", pcm, 0, None), 70000), (("X   ", pcm, 0, 0x2000), 1 << 20)):
    try:
        m.make_image("D5", 1, 0, [args[0]], args[1])
        raise SystemExit("accepted an image it should refuse")
    except m.Failed:
        pass

# Regions: clear of the settings sectors; D5 and CM never overlap, so a Pico 2
# keeps both; every other overlap is caught by the checksum at boot.
lay = json.loads((ROOT / "tools/rom_region/layout.json").read_text())
for flash in (4, 16):
    for k, v in lay.items():
        if k != "comment" and str(flash) in v:
            r = v[str(flash)]
            assert r["base"] % 4096 == 0 and r["base"] + r["size"] <= (flash << 20) - 8192, (k, flash)
    d, c = lay["D5"][str(flash)], lay["CM"][str(flash)]
    assert d["base"] + d["size"] <= c["base"]

rnd = random.Random(1)

# The M1 packing: every predictor, width and shift, for rom_region_test to unpack.
import math  # noqa: E402
import m1_pack  # noqa: E402
x = [0] * 64 + [32767, -32768] * 32 + [-1] * 64 + [-32768] * 64 + [32767] * 64
x += [rnd.randint(-(1 << b) // 2, (1 << b) // 2 - 1) for b in range(1, 17) for _ in range(128)]
x += [int(30000 * math.sin(i / 40)) for i in range(640)]
x += [max(-32768, min(32767, 300 * i - 20000)) for i in range(128)]
x += [(rnd.randint(-8, 7) << s) for s in range(0, 13) for _ in range(64)]
x += [rnd.randint(-32768, 32767) for _ in range(-len(x) % 64)]
raw = struct.pack(f"<{len(x)}h", *x)
directory, payload = m1_pack.pack(raw)
(out / "m1_raw.bin").write_bytes(raw)
(out / "m1_dir.bin").write_bytes(directory)
(out / "m1_dat.bin").write_bytes(payload)
with tempfile.TemporaryDirectory() as t:
    roms, tmp = pathlib.Path(t, "roms"), pathlib.Path(t, "tmp")
    roms.mkdir()
    tmp.mkdir()
    for names in (("mks20_151797%d.BIN" % n for n in range(36, 42)),
                  ("MK80_IC%d.bin" % n for n in (5, 6, 7))):
        for n in names:
            (roms / n).write_bytes(rnd.randbytes(0x20000))
    for i in range(16):
        (roms / f"pack_p{i}.rdp").write_bytes(b"RDP3" + bytes([i]) * (1001 + i))
    for flash, model, first, n in ((4, "MKS20", 0, 8), (4, "MK80", 8, 8), (16, "BOTH", 0, 16)):
        sections, variant, _ = m.build_rd(roms, tmp, flash, model)
        image = m.make_image("RD", 1, variant, sections, lay["RD"][str(flash)]["size"])
        got = {s[0].decode(): image[s[1]:s[1] + s[2]] for s in m.check_image(image)[4]}
        for i in range(n):
            assert got[f"PK{i:02d}"] == (roms / f"pack_p{first + i}.rdp").read_bytes()
        assert all(s[1] % 4 == 0 for s in m.check_image(image)[4])
    # JV, the full set: verbatim tables, wave data behind them.
    rom2 = bytearray(0x40000)
    for base in (0x8CE0, 0x10CE0, 0x18CE0):
        for i in range(64):
            rom2[base + i * 0x16A:base + i * 0x16A + 12] = b"Test patch  "
    (roms / "jv880_rom2_1.0.1.bin").write_bytes(rom2)
    for n in ("jv880_waverom1.bin", "jv880_waverom2.bin"):
        (roms / n).write_bytes(rnd.randbytes(0x200000))
    try:
        sections, variant, _ = m.build_jv(roms, tmp, 16, None)
    except m.Failed as e:
        raise SystemExit(f"JV: {e}")
    image = m.make_image("JV", 1, variant, sections, lay["JV"]["16"]["size"])
    assert image[0x1000:0x41000] == rom2 and len(image) == 0x441000
print("image and uf2 writer: ok")
