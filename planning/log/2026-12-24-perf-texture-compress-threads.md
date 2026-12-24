# Faster mission loads: threads and less reading (2026-12-24)

Branch `perf/texture-compress-threads`, on top of `feat/mission-preload`. Steps 2 to 4 of
`planning/future-features/MISSION-PRELOAD.md`, which has the figures.

- **Textures are compressed on up to four threads** during a load (`mclib/texture_packer.*`).
- **The ground bake is shared out over threads** (`mclib/load_threads.h`), same result.
  `MC2_LOAD_THREADS` sets the number for both; 0 is none.
- **Text files are read once**, not once a line (`mclib/file.cpp`).
- **Terrain source tiles are read when a transition is painted from them**, not always.

On a Quest 3: `m1_0101` 8.3 to 8.8 s, now 2.4; `mw2_7_1` 7.8 s, now 2.9 to 3.3; `mc2_14` 2.9 s, now 2.0.

Verified:

- Unit tests (x64 GCC, desktop GL). The new line-reading test also passes on the old
  `file.cpp`, so it pins the old behaviour. ThreadSanitizer on the texture packer's tests: clean.
- `[STATEHASH]` the same with the threads on and off, and as before: `mc2_01`, `mc2_14`,
  Omnitech `mw2_7_1`.
- Against the build before, a frame of `mc2_14`, `mw2_5_1` and `mw2_7_1` is the same to the
  byte, and so are the 59 tiles `mw2_7_1` paints. `mc2_01` differs in about 30 pixels, in a
  spot where the old build differs from itself on every run.
- Android arm64 GLES: built, and run on a Quest 3.

Not verified: a Quest 2, the Pi, Windows, Clang and Linux GLES builds (CI), the threads under
ThreadSanitizer in the full game, and nobody has looked at the picture in the headset.
