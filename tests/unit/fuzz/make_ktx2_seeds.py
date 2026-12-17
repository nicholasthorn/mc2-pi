#!/usr/bin/env python3
"""Writes the KTX2 fuzz seeds, corpus/ktx2/: one small texture per format,
every block one plain colour. Made here so that no one's art is in them.

usage: python3 tests/unit/fuzz/make_ktx2_seeds.py
"""

import struct
from pathlib import Path

MAGIC = b"\xabKTX 20\xbb\r\n\x1a\n"


def ktx2(vk_format, width, height, levels):
    """A file holding levels (bytes, the full size first), stored plain."""
    header = MAGIC + struct.pack("<9I", vk_format, 1, width, height, 0, 0, 1, len(levels), 0)
    header += struct.pack("<4I2Q", 0, 0, 0, 0, 0, 0)
    offset = len(header) + 24 * len(levels)
    index, data = b"", b""
    # the smallest level comes first in the file, as the specification asks
    offsets = {}
    for i in reversed(range(len(levels))):
        data += b"\0" * (-(offset + len(data)) % 16)
        offsets[i] = offset + len(data)
        data += levels[i]
    for i, level in enumerate(levels):
        index += struct.pack("<3Q", offsets[i], len(level), len(level))
    return header + index + data


def chain(width, height, block_width, block_height, block):
    levels = []
    while True:
        blocks = -(-width // block_width) * -(-height // block_height)
        levels.append(block * blocks)
        if width == height == 1:
            return levels
        width, height = max(width // 2, 1), max(height // 2, 1)


def bc7(r, g, b, a):
    """One BC7 block of one colour (mode 6, 7 bits a channel plus a shared one)."""
    bits = 1 << 6
    at = 7
    for channel in (r, g, b, a):
        for _ in range(2):
            bits |= (channel >> 1) << at
            at += 7
    return bits.to_bytes(16, "little")


BC1 = struct.pack("<HHI", 0xF800, 0x001F, 0xE4E4E4E4)      # red, blue and the two between
BC3 = bytes([200, 100]) + bytes([0x88, 0xC6, 0xFA] * 2) + BC1
ETC2 = bytes([0x88, 0x44, 0xCC, 0x00, 0, 0, 0, 0])
ASTC = b"\xfc\xfd\xff\xff\xff\xff\xff\xff" + struct.pack("<4H", 0xFFFF, 0x8000, 0, 0xFFFF)

SEEDS = {
    "rgba8-mips": ktx2(37, 8, 4, chain(8, 4, 1, 1, bytes([10, 20, 30, 40]))),
    "rgba8-srgb": ktx2(43, 2, 2, [bytes(range(16))]),
    "bc1-rgb": ktx2(131, 8, 8, chain(8, 8, 4, 4, BC1)),
    "bc1-rgba": ktx2(133, 5, 3, [BC1 * 2]),
    "bc3": ktx2(137, 16, 8, chain(16, 8, 4, 4, BC3)),
    "bc7": ktx2(145, 16, 16, chain(16, 16, 4, 4, bc7(200, 100, 50, 254))),
    "etc2-rgb": ktx2(147, 8, 8, chain(8, 8, 4, 4, ETC2)),
    "etc2-rgba": ktx2(151, 8, 8, [(bytes([255, 0x10]) + b"\0" * 6 + ETC2) * 4]),
    "astc-4x4": ktx2(157, 8, 8, chain(8, 8, 4, 4, ASTC)),
    "astc-12x12": ktx2(184, 16, 16, chain(16, 16, 12, 12, ASTC)),
    # a level at an odd offset, which the decoder read as words
    "bc1-odd-offset": ktx2(131, 4, 4, [b"\0" + BC1])[:80] + struct.pack("<3Q", 105, 8, 8) + b"\0" + BC1,
    # turned down: an offset that wraps when the length is added
    "bad-offset-wraps": ktx2(37, 1, 1, [b"\0" * 4])[:80] + struct.pack("<3Q", 2**64 - 4, 4, 4),
}

if __name__ == "__main__":
    out = Path(__file__).resolve().parent / "corpus" / "ktx2"
    out.mkdir(parents=True, exist_ok=True)
    for name, data in SEEDS.items():
        (out / f"{name}.ktx2").write_bytes(data)
        print(f"{name}.ktx2: {len(data)} bytes")
