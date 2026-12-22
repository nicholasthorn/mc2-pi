# 2026-12-22: the table's clear circle is passed, not shared (`refactor/table-clear`)

Phase 2, item 4 (`ARCHITECTURE-REFACTORING.md`). The mission measured how much of
the screen the interface leaves clear, and the tabletop's camera read it, through
a global. It outlived its mission and its resolution: the next one was framed by
the old measurement for up to a second.

- `vr_eye::TableClear` holds the radius with the size of the screen it was measured
  on. The mission measures it and gives it to its camera; a new camera has none.
- `vr_eye::tableShape` is the camera's formula, moved out as it was and tested.
- Measured once a second as before, and at once for a new mission's camera or
  another resolution.

Within one mission at one resolution the framing is what it was.
