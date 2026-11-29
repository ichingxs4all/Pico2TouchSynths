# SPDX-License-Identifier: GPL-3.0-or-later
"""Lossless packing of the M1's PCM; the format is described in
instruments/PicoFaceM1/include/m1_engine/m1_pcm_pack.h."""
import array
import struct
import sys

BLOCK = 64


def _width(lo, hi):
    """Bits of two's complement that hold lo..hi; 0 for nothing but zeros."""
    if lo == hi == 0:
        return 0
    return max(hi.bit_length(), (~lo).bit_length() if lo < 0 else 0) + 1


def pack(pcm):
    """(directory, payload) of 16-bit little-endian samples."""
    w = array.array("h", pcm)
    if sys.byteorder == "big":
        w.byteswap()
    if len(w) % BLOCK:
        raise ValueError("length is not a multiple of the block")
    n = len(w) // BLOCK
    directory, payload = bytearray(struct.pack("<II", len(w), n)), bytearray()
    for b in range(n):
        at = b * BLOCK
        x = w[at:at + BLOCK]
        bits = 0
        for v in x:
            bits |= v
        shift = ((bits & -bits).bit_length() - 1) if bits else 0
        p1 = w[at - 1] >> shift if at else 0
        p2 = w[at - 2] >> shift if at else 0
        y = [p2, p1] + [v >> shift for v in x]
        cand = (y[2:],
                [c - q for q, c in zip(y[1:], y[2:])],
                [c - 2 * q + o for o, q, c in zip(y, y[1:], y[2:])])
        widths = [_width(min(r), max(r)) for r in cand]
        mode = min(range(3), key=lambda i: (widths[i], i))
        wid = widths[mode]
        off = len(payload) // 8
        if off >= 1 << 19 or wid > 16:
            raise ValueError("block does not fit the format")
        directory += struct.pack("<Ihh", off | wid << 19 | shift << 24 | mode << 28, p1, p2)
        acc, mask = 0, (1 << wid) - 1
        for i, r in enumerate(cand[mode]):
            acc |= (r & mask) << (i * wid)
        payload += acc.to_bytes(8 * wid, "little")
    return bytes(directory), bytes(payload) + b"\0" * 8     # the decoder reads ahead
