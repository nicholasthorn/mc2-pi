- 2026-12-19: Impact decals (`future-features/GRAPHICS-TERRAIN.md` PR 6,
  `REMASTER-ALIGNMENT.md` item 20, option `ImpactDecals` 0-2): scorch and
  blast marks where shots miss onto the ground and where explosions with a
  damage radius go off near it, by weapon class with the remaster's sizes
  and lives, in a ring of 96 (Low) or 256 (Full) that refreshes and grows a
  mark hit again. Our own art, made from noise at load. Drawn in the crater
  pass, lit and fogged as the craters are. On by default on desktop GL, off
  on GLES until measured. Render-only.
