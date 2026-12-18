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
