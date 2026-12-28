#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a ROM image for the flash region a PicoFace firmware reads it from.

    make_rom_uf2.py d5|cm|jv|rd|m1 [--roms DIR] [--flash 4|16]
                    [--model MKS20|MK80|BOTH] [-o OUT.uf2]
    make_rom_uf2.py --check FILE.uf2

The result is a .uf2 to drop on the board once, in BOOTSEL mode like any
firmware. It writes only the ROM region and leaves the firmware alone.

    --roms    your ROM files; default instruments/PicoFace<X>/roms
    --flash   the board's flash in MB: 4 (Pico 2, the default) or 16
    --model   RD only: MKS20 (default) or MK80 with 4 MB; BOTH with 16 MB
    -o        default installer/rom_images/, named as the firmware asks for it

Needs Python 3.8 or later and nothing else. The image holds ROM data: it is
yours to flash, not to pass on. .gitignore keeps it out of the repository.
"""
import argparse
import json
import os
import pathlib
import re
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
TOOLS = ROOT / "tools"
LAYOUT = json.loads((HERE / "layout.json").read_text())

MAGIC = b"PICOROM1"
HEADER = 4096
FLASH = 0x10000000
UF2_MAGIC = (0x0A324655, 0x9E5D5157, 0x0AB16F30)
# "Absolute": the bootrom writes it where it says, whatever is already on the
# chip, and does not take it for a program.
FAMILY_ABSOLUTE = 0xE48BFF57


class Failed(Exception):
    pass


def run(script, *args):
    r = subprocess.run([sys.executable, str(TOOLS / script), *map(str, args)],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode:
        raise Failed(r.stdout.strip() or f"{script} failed")


# --- one builder per instrument: a list of (tag, data, count, fixed offset) -------
# A fixed offset is one the firmware has as a linker symbol (instrument.cmake).

def build_d5(roms, tmp, flash, model):
    sys.path.insert(0, str(TOOLS / "d5_extract"))
    import d5_make_blob
    import d5_make_tables
    import d5_syx_to_patches as syx
    from d5_rom import D5RomSet
    try:
        pcm = d5_make_blob.pcm_bytes(D5RomSet(str(roms)))
    except FileNotFoundError as e:
        raise Failed(str(e))
    if len(pcm) != 0x80000:
        raise Failed(f"decoded PCM is {len(pcm)} bytes, expected 524288")
    tables, curves = d5_make_tables.region_tables(str(roms))
    if curves:
        print(f"  note: this program EPROM lacks {len(curves)} of the parameter tables that "
              f"v2.22 has ({', '.join(curves)}); approximate curves take their place and the "
              "sound differs slightly")
    sections = [("PCM ", pcm, 0, 0x1000), ("TABL", tables, 0, None)]

    dumps = sorted(p for p in roms.iterdir() if p.suffix.lower() == ".syx")
    # The factory card leads, so patch 1 does not move when banks join.
    dumps.sort(key=lambda p: p.name != "PND50-00.syx")
    if dumps:
        try:
            patches, names = syx.read_banks([str(p) for p in dumps])
        except SystemExit as e:
            raise Failed(f"patch banks: {e}")
        pn = b"".join(n.encode("ascii").ljust(19, b"\0") for n in names)
        sections += [("PTCH", b"".join(patches), len(patches), None),
                     ("PNAM", pn, len(names), None)]
        print(f"  {len(patches)} patches from {', '.join(p.name for p in dumps)}")
    else:
        print("  no .syx patch bank found: the firmware will play its eight "
              "built-in presets")
    return sections, 0, "PicoFaceD5_ROM.uf2"


def build_cm(roms, tmp, flash, model):
    run("cm_extract/cm_make_blob.py", roms, tmp)
    return ([("CTRL", (tmp / "cm_control.bin").read_bytes(), 0, 0x1000),
             ("PCM ", (tmp / "cm_pcm.bin").read_bytes(), 0, 0x11000)],
            0, "PicoFaceCM_ROM.uf2")


def check_jv_rom2(path):
    """The tables have to be where the firmware has them hard-coded."""
    data = path.read_bytes()
    for base in (0x8CE0, 0x10CE0, 0x18CE0):
        for i in range(64):
            name = data[base + i * 0x16A:][:12]
            if not all(32 <= c < 127 for c in name):
                raise Failed(f"{path.name}: no patch names where the firmware expects them; "
                             "not a JV-880 rom2 of a supported version")
    return data


def build_jv(roms, tmp, flash, model):
    # rom2 dumps carry their version in the name (jv880_rom2_1.0.1.bin). Staged
    # under the names the converter wants, which also keeps its cache out of roms/.
    rom2 = sorted(p for p in roms.glob("jv880_rom2*.bin") if p.stat().st_size == 0x40000)
    waves = [roms / f"jv880_waverom{i}.bin" for i in (1, 2)]
    missing = [p.name for p in waves if not p.exists()] + ([] if rom2 else ["jv880_rom2*.bin (256 KB)"])
    if missing:
        raise Failed(f"missing from {roms}: {', '.join(missing)}")
    stage = tmp / "stage"
    stage.mkdir()
    (stage / "jv880_rom2.bin").write_bytes(check_jv_rom2(rom2[-1]))
    for w in waves:
        (stage / w.name).write_bytes(w.read_bytes())
    print(f"  tables from {rom2[-1].name}")
    run("jv_extract/jv_make_blob.py", stage, tmp, *(["--banks=A,B"] if flash == 4 else []))
    return ([("ROM2", (tmp / "jv_rom2.bin").read_bytes(), 0, 0x1000),
             ("WAVE", (tmp / "jv_wave.bin").read_bytes(), 0, 0x41000)],
            1 if flash == 4 else 0,
            "PicoFaceJV_4MB_ROM.uf2" if flash == 4 else "PicoFaceJV_ROM.uf2")


def build_rd(roms, tmp, flash, model):
    model = model or ("MKS20" if flash == 4 else "BOTH")
    if (model == "BOTH") != (flash == 16):
        raise Failed("the RD's --model is MKS20 or MK80 with --flash 4, BOTH with --flash 16")
    banks = {"MKS20": "ab", "MK80": "m", "BOTH": "abm"}[model]
    first, n = {"MKS20": (0, 8), "MK80": (8, 8), "BOTH": (0, 16)}[model]
    packs = [roms / f"pack_p{first + i}.rdp" for i in range(n)]
    missing = [p.name for p in packs if not p.exists()]
    if missing:
        raise Failed(f"missing from {roms}: {', '.join(missing)} "
                     "(see instruments/PicoFaceRD/README.md)")
    run("rd_extract/rd_make_rom.py", f"--model={model}", roms, tmp / "rd_rom.blob")
    blob = (tmp / "rd_rom.blob").read_bytes()
    sections, at = [], 0
    for tag, size in [(f"BNK{b}", 0x80000) for b in banks] + [("PHEX", 0x40000), ("SMEX", 0x10000)]:
        sections.append((tag, blob[at:at + size], 0, HEADER + at))
        at += size
    if at != len(blob):
        raise Failed(f"RD blob is {len(blob)} bytes, expected {at}")
    sections += [(f"PK{i:02d}", p.read_bytes(), 0, None) for i, p in enumerate(packs)]
    return (sections, {"BOTH": 0, "MKS20": 1, "MK80": 2}[model],
            "PicoFaceRD_ROM.uf2" if model == "BOTH" else f"PicoFaceRD_{model}_ROM.uf2")


def build_m1(roms, tmp, flash, model):
    run("m1_extract/m1_make_blob.py", roms, tmp)
    sys.path.insert(0, str(HERE))
    import m1_image
    tables = m1_image.build(str(tmp / "m1_rom_tables.h"))
    if flash == 4:
        import m1_pack
        pcm = (tmp / "m1_pcm.bin").read_bytes()
        directory, payload = m1_pack.pack(pcm)
        print(f"  PCM packed losslessly: {len(pcm)} -> {len(directory) + len(payload)} bytes")
        return ([("TABL", tables, 0, 0x1000), ("PDIR", directory, 0, None),
                 ("PDAT", payload, 0, None)], 1, "PicoFaceM1_4MB_ROM.uf2")
    return ([("PCM ", (tmp / "m1_pcm.bin").read_bytes(), 0, 0x1000),
             ("TABL", tables, 0, 0x401000)],
            0, "PicoFaceM1_ROM.uf2")


BUILD = {"d5": build_d5, "cm": build_cm, "jv": build_jv, "rd": build_rd, "m1": build_m1}


# --- the image ---------------------------------------------------------------------

def make_image(ident, version, variant, sections, size):
    body = bytearray(HEADER)
    table = []
    for tag, data, count, fixed in sections:
        body += b"\0" * (-len(body) % 16)
        if fixed is not None and fixed != len(body):
            raise Failed(f"section {tag} lands at {len(body):#x}, the firmware expects {fixed:#x}")
        table.append(struct.pack("<4sIII", tag.encode("ascii"), len(body), len(data), count))
        body += data
    if len(body) > size:
        raise Failed(f"{len(body)} bytes of ROM data do not fit the {size} byte region")
    struct.pack_into("<8s4sIII", body, 0, MAGIC, ident.encode("ascii"), version, variant, len(body))
    struct.pack_into("<I", body, 28, len(table))
    body[32:32 + 16 * len(table)] = b"".join(table)
    crc = zlib.crc32(bytes(body[28:]), zlib.crc32(bytes(body[:24])))
    struct.pack_into("<I", body, 24, crc)
    return bytes(body)


def to_uf2(image, addr):
    # Whole sectors: the bootrom erases what it writes, and nothing of an older
    # image stays behind in the last one.
    image += b"\xff" * (-len(image) % 4096)
    n = len(image) // 256
    out = bytearray()
    for i in range(n):
        out += struct.pack("<IIIIIIII", UF2_MAGIC[0], UF2_MAGIC[1], 0x2000, addr + 256 * i,
                           256, i, n, FAMILY_ABSOLUTE)
        out += image[256 * i:256 * i + 256].ljust(476, b"\0")
        out += struct.pack("<I", UF2_MAGIC[2])
    return bytes(out)


def from_uf2(data):
    """(address, image) of a .uf2 this tool wrote."""
    if not data or len(data) % 512:
        raise Failed("not a .uf2")
    start, image = None, bytearray()
    for i in range(0, len(data), 512):
        m0, m1, flags, addr, n, no, total, fam = struct.unpack_from("<IIIIIIII", data, i)
        if (m0, m1) != UF2_MAGIC[:2] or fam != FAMILY_ABSOLUTE or n != 256 \
                or no != i // 512 or total != len(data) // 512:
            raise Failed("not a .uf2 written by make_rom_uf2.py")
        if start is None:
            start = addr
        if addr != start + len(image):
            raise Failed("blocks are not contiguous")
        image += data[i + 32:i + 32 + n]
    return start, bytes(image)


def check_image(image):
    if image[:8] != MAGIC:
        raise Failed("no ROM image header")
    ident, version, variant, total, crc, n = struct.unpack_from("<4sIIIII", image, 8)
    if total > len(image) or zlib.crc32(image[28:total], zlib.crc32(image[:24])) != crc:
        raise Failed("checksum does not match")
    sections = [struct.unpack_from("<4sIII", image, 32 + 16 * i) for i in range(n)]
    return ident.rstrip(b"\0").decode(), version, variant, total, sections


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("instrument", nargs="?", choices=sorted(BUILD), type=str.lower)
    ap.add_argument("--roms", type=pathlib.Path)
    ap.add_argument("--flash", type=int, choices=(4, 16), default=4)
    ap.add_argument("--model", choices=("MKS20", "MK80", "BOTH"), type=str.upper)
    ap.add_argument("-o", "--out", type=pathlib.Path)
    ap.add_argument("--check", type=pathlib.Path, metavar="FILE.uf2")
    a = ap.parse_args()
    try:
        if a.check:
            addr, image = from_uf2(a.check.read_bytes())
            ident, version, variant, total, sections = check_image(image)
            print(f"{a.check.name}: {ident}, layout {version}, variant {variant}, "
                  f"{total} bytes at {addr:#x}, checksum good")
            for tag, off, n, count in sections:
                print(f"  {tag.decode()}  at {addr + off:#x}  {n} bytes"
                      + (f", {count} entries" if count else ""))
            return 0
        if not a.instrument:
            ap.error("name an instrument: d5, cm, jv, rd or m1")
        if a.model and a.instrument != "rd":
            ap.error("--model is for the RD")
        ident = a.instrument.upper()
        conf = LAYOUT[ident].get(str(a.flash))
        if not conf:
            raise Failed(f"the {ident}'s ROM data does not fit a {a.flash} MB board (use --flash 16)")
        roms = a.roms or ROOT / "instruments" / f"PicoFace{ident}" / "roms"
        if not roms.is_dir():
            raise Failed(f"no folder {roms} - put your ROM files there or name one with --roms")
        with tempfile.TemporaryDirectory() as t:
            sections, variant, name = BUILD[a.instrument](roms, pathlib.Path(t), a.flash, a.model)
        image = make_image(ident, LAYOUT[ident]["version"], variant, sections, conf["size"])
        uf2 = to_uf2(image, FLASH + conf["base"])
        _, back = from_uf2(uf2)
        check_image(back)
        out = a.out or ROOT / "installer" / "rom_images" / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(uf2)
        print(f"{out}: {len(image)} bytes of flash at {FLASH + conf['base']:#x}, "
              f"for a {a.flash} MB board")
        return 0
    except (Failed, OSError, ValueError) as e:
        print(f"make_rom_uf2: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
