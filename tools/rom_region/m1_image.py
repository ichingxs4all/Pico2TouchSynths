# SPDX-License-Identifier: GPL-3.0-or-later
"""The M1's tables as the bytes of m1rom::RomImage.

Builds the structs with ctypes from the C++ headers themselves (natural
alignment, little endian, as on the RP2350) and fills them from the
m1_rom_tables.h that tools/m1_extract/m1_make_blob.py generates.
"""
import ast
import ctypes
import os
import re

INC = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                   "..", "..", "instruments", "PicoFaceM1", "include")
BASE = {"int8_t": ctypes.c_int8, "uint8_t": ctypes.c_uint8, "char": ctypes.c_char,
        "int16_t": ctypes.c_int16, "uint16_t": ctypes.c_uint16,
        "int32_t": ctypes.c_int32, "uint32_t": ctypes.c_uint32,
        "float": ctypes.c_float}


def structs():
    types = dict(BASE)
    for name in ("m1_engine/m1_fx.h", "m1_engine/m1_engine.h", "m1_rom_image.h"):
        src = re.sub(r"//[^\n]*", "", open(os.path.join(INC, name)).read())
        for m in re.finditer(r"struct (\w+)\s*\{([^{}]*)\};", src):
            fields = []
            for decl in m.group(2).split(";"):
                decl = decl.strip()
                if not decl:
                    continue
                t, rest = decl.split(None, 1)
                t = t.replace("m1::", "")
                if t not in types:
                    break               # a struct the image does not use
                # every declarator, "a[4]" or "a[4][98]"
                for d in rest.split(","):
                    dm = re.fullmatch(r"(\w+)((?:\[\w+(?: \+ \w+)?\])*)", d.strip())
                    if not dm:
                        break
                    ct = types[t]
                    for n in reversed(re.findall(r"\[([^\]]+)\]", dm.group(2))):
                        ct = ct * sum(int(x, 0) for x in n.split("+"))
                    fields.append((dm.group(1), ct))
                else:
                    continue
                break
            else:
                types[m.group(1)] = type(m.group(1), (ctypes.LittleEndianStructure,),
                                         {"_fields_": fields})
    return types


def parse_init(text):
    """A C++ brace initializer as nested lists."""
    text = re.sub(r"(?<=[0-9.])f\b", "", text)
    if '"' in text:
        parts = re.split(r'("[^"]*")', text)
    else:
        parts = [text]
    parts = [p if p.startswith('"') else p.replace("{", "[").replace("}", "]") for p in parts]
    return ast.literal_eval("".join(parts).strip())


def fill(ct, val):
    """A ctypes value of type ct from nested lists; short lists leave zeros."""
    if issubclass(ct, ctypes.Array):
        if isinstance(val, str):
            raw = val.encode("latin1")
            if len(raw) >= ct._length_:
                raise ValueError(f"string {val!r} does not fit {ct._length_} bytes")
            return ct.from_buffer_copy(raw.ljust(ct._length_, b"\0"))
        if len(val) > ct._length_:
            raise ValueError(f"{len(val)} elements for {ct}")
        out = ct()
        for i, v in enumerate(val):
            out[i] = fill(ct._type_, v)
        return out
    if issubclass(ct, ctypes.Structure):
        if len(val) > len(ct._fields_):
            raise ValueError(f"{len(val)} values for {ct.__name__}")
        out = ct()
        for (name, ft), v in zip(ct._fields_, val):
            v = fill(ft, v)
            # A char array goes into a struct as bytes, and only so.
            setattr(out, name, v.value if getattr(ft, "_type_", None) is ctypes.c_char else v)
        return out
    if not issubclass(ct, ctypes.c_float):
        if ct(val).value != val:
            raise ValueError(f"{val} out of range for {ct.__name__}")
    return ct(val)


def build(tables_h):
    types = structs()
    image = types["RomImage"]()
    src = open(tables_h, encoding="utf-8").read()
    found = {}
    for m in re.finditer(r"static const ([\w:]+(?: ?\w+)*\*? ?(?:const)?) ?(k\w+)(?:\[[^\]]*\])? = (.*?);\n",
                         src, re.S):
        found[m.group(2)] = m.group(3)
    for name, ct in types["RomImage"]._fields_:
        if name == "kSplitCount":
            continue
        if name not in found:
            raise ValueError(f"{name} is not in {tables_h}")
        val = parse_init(found[name])
        if issubclass(ct, ctypes.Array) and name not in ("kSplits", "kDrums") \
                and len(val) != ct._length_:
            raise ValueError(f"{name}: {len(val)} elements, expected {ct._length_}")
        if name == "kSplits":
            image.kSplitCount = len(val)
        v = fill(ct, val)
        setattr(image, name, v)
    return bytes(image)
