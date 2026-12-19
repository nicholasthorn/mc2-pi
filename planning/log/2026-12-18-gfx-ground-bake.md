- 2026-12-18: Baked ground shadows and AO (`future-features/GRAPHICS-TERRAIN.md`
  PR 2, `REMASTER-ALIGNMENT.md` item 20): a map-wide ground-term texture baked on
  the mission's first frame (building and tree shadows along the mission's own
  sun, terrain-shape and building-base AO, water depth), read by a new
  `gos_terrain` material that rebuilds world position from the projected
  vertices; static objects in the bake draw no runtime shadow, and fallen ones
  are baked out. `[STATEHASH]` unchanged.
