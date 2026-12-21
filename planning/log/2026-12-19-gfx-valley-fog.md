- 2026-12-19: Valley fog (`future-features/GRAPHICS-TERRAIN.md` PR 4,
  `REMASTER-ALIGNMENT.md` item 20, option `ValleyFog` 0-2): fog banks in the
  low ground, added to the fog the game already computes for the terrain's
  vertices, the CPU-lit objects, craters and missiles (one helper,
  `mclib/valleyfog.h`), and per object on the GPU-lit meshes. A fog floor is
  baked from the terrain at the first gameplay frame. Stock mc2_03 has it
  (the remaster's 220 wu, coverage 0.45), in the mission's fog colour; a
  mission adds it with a `[ValleyFog]` block. On by default on desktop GL,
  off on GLES until measured. Render-only.
