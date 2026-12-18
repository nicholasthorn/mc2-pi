# Basis Universal KTX2 textures (2026-12-18)

Step 18 of `REMASTER-ALIGNMENT.md`, a fourth part: one `.ktx2` for every
device.

- A mod's ETC1S (BasisLZ) or UASTC (plain or Zstd) file is transcoded at load
  to BC7 (else BC1/BC3) on desktop GL, ASTC 4x4 (else ETC2) on GLES, RGBA8
  when none fits, from the driver answer the upload already asked for.
- Binomial's transcoder `v1_60` and its Zstd decompressor are vendored in
  `thirdparty/basisu` (Apache-2.0, BSD), the remaster's copy byte for byte;
  no encoder. The reader checks the descriptor, the ETC1S tables and every
  level before the transcoder sees the file, and a file it turns down is
  logged and the TGA read.
- Painted textures still need RGBA8. Locking a Basis texture transcodes its
  pixels, so paint and the interface read real ones.
- `MC2_BASIS_TARGET` forces a target, to compare them. Unit tests, seeds made
  by a script with `basisu`, and the KTX2 fuzz target transcodes what it
  reads. `MOD-TEXTURES.md` has the commands; the Quest and Pi checks are in
  `HARDWARE-TESTS.md`.
- UBSan in CI found three misaligned or overflowing reads in the vendored
  code: the transcoder builds with `BASISD_USE_UNALIGNED_WORD_READS=0`, the
  reader turns down a UASTC level that is not 16-byte aligned (the KTX2
  rule) and the transcode copies a file that starts unaligned, and Zstd's
  sequence loop has one local change (`MC2:`, zstd 1.5's order). Both fuzz
  inputs are `bad-` seeds.
- Verified under llvmpipe: stock data unchanged with `-deterministic` at 3000
  frames on GL and GLES (mc2_01 `b0a33e94`, mc2_19 `c69d4bf5`); every stock
  128 object texture as ETC1S and as UASTC drawn on GL (BC7) and GLES (ASTC,
  and ETC2 forced), screenshots against the TGA. Without mip levels the
  difference is under 1 RMS; with them, alpha-tested fences turn solid, so
  `MOD-TEXTURES.md` says to leave mips off cut-out textures. The Quest APK
  and the Pi, Linux and Windows packages build in `release.yml`.
