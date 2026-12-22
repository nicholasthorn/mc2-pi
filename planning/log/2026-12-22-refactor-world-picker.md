# 2026-12-22: VR pointing in files of its own (`refactor/world-picker`)

Phase 3 of `ARCHITECTURE-REFACTORING.md`, two items. Nothing plays differently.

- What a controller points at (interface, world, nothing), which presses count and
  where a click or a drag stays was in the middle of `gos_xr`'s OpenXR code, where
  no test could reach it. It is `utils/vr_pointer.*` now, with tests of the
  sequences a player makes: click, drag, over the panel, controller lost, mission over.
- The ray's pick was in `mission.cpp` and used its globals. `code/vr_world_pick.*` is
  given the camera, map, objects and interface; the geometry (nearest of ground,
  units and buildings) is `utils/world_pick.*`, unit tested.
