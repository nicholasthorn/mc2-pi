# basisu (transcoder only)

The Basis Universal transcoder, by Binomial LLC
(<https://github.com/BinomialLLC/basis_universal>), tag `v1_60`, commit
`323239a6a5ffa57d6570cfc403be99156e33a8b0`. Apache License 2.0: `LICENSE`.

- `transcoder/`: the release's `transcoder/` directory, unchanged.
- `zstd/`: from the release's `zstd/` directory: `zstddeclib.c`
  (Zstandard 1.4.9's single-file decompressor) and `zstd.h`. BSD licence:
  `zstd/LICENSE`. The encoder side (`zstd.c`) is left out. One local change,
  marked `MC2:` in `zstddeclib.c`: `ZSTD_decompressSequences_body` checks a
  sequence's error before adding its size to the output pointer, as zstd 1.5
  does. Added to the pointer first, an error code overflowed it (UBSan, found
  by the KTX2 fuzz target).
- The encoder (`encoder/`) is left out.

The same files and version as the Vulkan remaster's copy
(`3rdparty/basisu` at `c5bc87466`), compared byte for byte, but for that one
change. Built as
`mc2_basisu` in `GameOS/gameos/CMakeLists.txt`, with the targets the game does
not use (PVRTC, ATC, FXT1, EAC RG11, UASTC HDR) compiled out; called by
`GameOS/gameos/utils/ktx2_basis.cpp` (planning/future-features/KTX2-GLTF.md).

To update: copy `transcoder/`, `zstd/zstddeclib.c`, `zstd/zstd.h`,
`zstd/LICENSE` and `LICENSE` from the new tag, change the tag and commit here,
make the `MC2:` change again if the new zstd does not have it, and run the unit
tests and the KTX2 fuzz target. `BASISD_USE_UNALIGNED_WORD_READS=0` (CMake) keeps
the transcoder's x64 bit reader off unaligned loads.
