# Terrain KTX2 textures checked once (2026-12-18)

A follow-up to the Basis Universal textures (#310).

- Whether a cooked `.ktx2` can stand in for its TGA is now worked out once
  per texture and kept until the textures are flushed at the end of the
  mission (`CookedTextureVerdicts` in `mclib/cooked_texture.h`). Terrain
  detail and water textures were checked once by `terrtxm2.cpp` and again
  when loaded, so a Basis one was transcoded three times; now twice, like
  every other texture (the check and the upload).
- A file that cannot be used is also logged once instead of twice.
- Unit test for the cache. Verified: `check.sh` on desktop GL and the GLES
  build with its unit tests, in WSL.
