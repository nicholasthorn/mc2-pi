# 2026-12-22: the VR, AR and touch helpers cannot reach the game (`build/vr-helpers-target`)

Phase 6 of `ARCHITECTURE-REFACTORING.md`, a dependency check for each settled
boundary. The helpers that turn a head, stick, ray or finger into numbers
(`stereo`, `vr_*`, `table_anchor`, `ar_view`, `touch_*`, `screen_*`,
`input_latch`, `pointer_latch`) are now the static library `mc2_view_input`, held to the same rule as `mc2_mod_layers`
(`cmake/mc2_isolated_library.cmake`): an include of the game, SDL, GL or OpenXR
in them stops the build. Nothing about how the game runs changes.

Their twelve test files moved from `mc2_tests` to `mc2_view_input_tests`, which
links nothing of the game's; CTest runs it. A further library is now one
`mc2_isolated_library(...)`, its name and tests at the top of
`tests/unit/CMakeLists.txt`, and its name in `gameos`' link line.
