# basisu (transcoder only)

The Basis Universal transcoder, by Binomial LLC
(<https://github.com/BinomialLLC/basis_universal>), tag `v1_60`, commit
`323239a6a5ffa57d6570cfc403be99156e33a8b0`. Apache License 2.0: `LICENSE`.

- `transcoder/`: the release's `transcoder/` directory, unchanged.
- `zstd/`: from the release's `zstd/` directory: `zstddeclib.c`
  (Zstandard 1.4.9's single-file decompressor) and `zstd.h`. BSD licence:
  `zstd/LICENSE`. The encoder side (`zstd.c`) is left out. Two local changes,
  marked `MC2:` in `zstddeclib.c`, both UBSan findings of the KTX2 fuzz
  target:
  - `ZSTD_decompressSequences_body` checks a sequence's error before adding
    its size to the output pointer, as zstd 1.5 does. Added to the pointer
    first, an error code overflowed it.
  - `ZSTD_prefetchAddress` works out the address a match is prefetched from
    in `uintptr_t`. With corrupted input it lies before the buffer or is
    based on a null `dictEnd`, and pointer arithmetic there is undefined.
    zstd 1.5.6 marks its own version of this `no_sanitize` instead.
- The encoder (`encoder/`) is left out.

The same files and version as the Vulkan remaster's copy
(`3rdparty/basisu` at `c5bc87466`), compared byte for byte, but for those
changes. Built as
`mc2_basisu` in `GameOS/gameos/CMakeLists.txt`, with the targets the game does
not use (PVRTC, ATC, FXT1, EAC RG11, UASTC HDR) compiled out; called by
`GameOS/gameos/utils/ktx2_basis.cpp` (planning/future-features/KTX2-GLTF.md).

To update: copy `transcoder/`, `zstd/zstddeclib.c`, `zstd/zstd.h`,
`zstd/LICENSE` and `LICENSE` from the new tag, change the tag and commit here,
make the `MC2:` changes again where the new zstd does not have them, and run the unit
tests and the KTX2 fuzz target. `BASISD_USE_UNALIGNED_WORD_READS=0` (CMake) keeps
the transcoder's x64 bit reader off unaligned loads.
