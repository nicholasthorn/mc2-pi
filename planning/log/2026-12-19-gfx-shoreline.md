- 2026-12-19: Shoreline (`future-features/GRAPHICS-TERRAIN.md` PR 5,
  `REMASTER-ALIGNMENT.md` item 20, option `ShorelineLook` 0-2): a broken,
  drifting foam line, a lagoon tint over the shallows and a wet band on the
  land, from the signed water depth the ground term already bakes, in the
  terrain shader (`shaders/include/shoreline.hglsl`); level 2 adds foam
  bands running in to the shore. Needs `GroundAo`. On by default on desktop
  GL, off on GLES until measured. Render-only.
