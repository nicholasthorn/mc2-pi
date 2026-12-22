# 2026-12-22: `mod_layers` is a library that cannot reach the game (`build/mod-layers-target`)

Phase 6 of `ARCHITECTURE-REFACTORING.md`, the item on a small helper's own CMake
target. `mod_layers` and `mod_picker` (which mod folders are on, and which file a
read gets) are now the static library `mc2_mod_layers`, which the game and the
tests link. Nothing about how the game runs changes.

Three things keep it apart, in every CI configuration:

- **Its includes are read before it is compiled** (`cmake/mc2_isolated_library.cmake`):
  anything but a standard header or one of its own files stops the build and
  names the line. Building it alone would not catch this: a header beside the
  source, or SDL's in the system folder, is found without any include path.
- **`mc2_mod_layers_tests`** links it with its own tests and nothing else, so a
  call into the game fails to link. Its two test files moved there from
  `mc2_tests`, which builds it too, since CI asks for that target by name; CTest
  runs both. The one case that needs `gos_mods.h` is now `test_mods_active.cpp`.
- **The CTest `mc2_isolated_includes`** gives that check game, SDL, GL, OpenXR
  and Windows includes and expects each to be refused.

The next helper takes one `mc2_isolated_library(...)`, that library in the link
lines of `gameos`, `mc2_tests` and the fuzz targets, and a test program like this
one. `vr_controls` and `vr_eye`, which share `vr_math.h`, would go in one library.
The plan's phase 4 follow-up is ticked here too (PRs 367, 373 and
376).
