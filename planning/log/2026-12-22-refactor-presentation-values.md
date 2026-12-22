# 2026-12-22: the callers of `gos_IsVR` ask for what they need (`refactor/presentation-values`)

Phase 2, item 2 (`ARCHITECTURE-REFACTORING.md`). One flag answered for the mesh
path, culling, the ground's edge, the camera, the drag box and the sticks.

- `gos_GetPresentation()` (`gos_presentation.h`) gives a value for each of those,
  worked out from the session (headset, phone's tabletop, forced paths, on the
  table) by one tested function, each time it is asked: there is nothing to
  refresh when the tabletop, a cut or a session changes.
- What the controls do (`gos_GetControls()`: the stick, slow typing) is apart from
  how the picture is drawn, and each value has its own test.
- Every caller asks for its own value, and `gos_IsVR` is gone. The edge fade's two
  tests for the tabletop, in `terrain.cpp` and `txmmgr.cpp`, are one value.
- The four searches in `objmgr.cpp` share `selectable()`: what a headset can draw
  is still more than a player can select.
- The loops that draw the terrain and the objects ask once, before they start.

Each value is what `gos_IsVR` was, so nothing should look or play differently.
Checked on a PC against the code before it, a scripted battle on mc2_19 of 480
frames, flat, `-stereo`, `MC2_VR_PATHS=1` and that with a turned head, on desktop
GL and GLES (llvmpipe): the same game state every frame. Screenshots are
identical on GLES; on desktop GL they differ as two runs of one build do. Frame
times are level. Not run on a headset, a phone or the Pi; the steps are in
`HARDWARE-TESTS.md`.
