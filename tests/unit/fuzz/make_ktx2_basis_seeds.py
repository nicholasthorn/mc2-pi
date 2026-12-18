#!/usr/bin/env python3
"""Writes the Basis Universal KTX2 fuzz seeds, corpus/ktx2/basis-*.ktx2: small
pictures drawn here (no one's art), encoded with Binomial's basisu tool.

The KTX2 header, descriptor and ETC1S tables are made by the encoder, not by
this script, so the seeds are what a modder's tool writes. Needs `basisu` on
the PATH (Ubuntu: apt install gpu-basis-universal; this was run with 2.0.2).
The seeds are kept in the repository, so CI does not need it.

usage: python3 tests/unit/fuzz/make_ktx2_basis_seeds.py
"""

import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def tga(path, width, height, alpha):
    """An uncompressed 32-bit TGA, top row first: a colour ramp, a checker
    and, with alpha, a ramp in alpha."""
    pixels = bytearray()
    for y in range(height):
        for x in range(width):
            r = x * 255 // max(width - 1, 1)
            g = y * 255 // max(height - 1, 1)
            b = 255 if (x // 4 + y // 4) % 2 else 0
            a = (x + y) * 255 // max(width + height - 2, 1) if alpha else 255
            pixels += bytes((b, g, r, a))      # TGA stores BGRA
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, width, height, 32, 0x28)
    path.write_bytes(header + pixels)


# name: picture size, alpha, encoder options
SEEDS = {
    "basis-etc1s-rgb": (16, 16, False, ["-mipmap"]),
    "basis-etc1s-rgba": (12, 8, True, []),
    "basis-uastc-rgb": (8, 8, False, ["-uastc", "-ktx2_no_zstandard"]),
    "basis-uastc-rgba-zstd": (16, 8, True, ["-uastc", "-mipmap"]),
}


def main():
    out = Path(__file__).resolve().parent / "corpus" / "ktx2"
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as scratch:
        scratch = Path(scratch)
        for name, (width, height, alpha, options) in SEEDS.items():
            picture = scratch / f"{name}.tga"
            tga(picture, width, height, alpha)
            target = out / f"{name}.ktx2"
            # -linear: the game samples in gamma space, and treats both the same
            command = ["basisu", "-ktx2", "-linear", *options, "-file", str(picture), "-output_file", str(target)]
            result = subprocess.run(command, capture_output=True, text=True)
            if result.returncode != 0:
                sys.exit(f"{name}: basisu failed\n{result.stdout}{result.stderr}")
            print(f"{name}.ktx2: {target.stat().st_size} bytes")

        # turned down: ETC1S whose first image says its colour slice runs past
        # the level (the transcoder would read past it without the reader's check)
        etc1s = bytearray((out / "basis-etc1s-rgba.ktx2").read_bytes())
        sgd_at = struct.unpack_from("<Q", etc1s, 64)[0]
        struct.pack_into("<I", etc1s, sgd_at + 20 + 8, 0x7FFFFFFF)
        (out / "bad-basis-etc1s-slice.ktx2").write_bytes(bytes(etc1s))
        print("bad-basis-etc1s-slice.ktx2")


if __name__ == "__main__":
    main()
