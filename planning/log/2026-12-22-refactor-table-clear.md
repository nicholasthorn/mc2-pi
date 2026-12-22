# 2026-12-22: the table's clear circle is passed, not shared (`refactor/table-clear`)

Phase 2, item 4 (`ARCHITECTURE-REFACTORING.md`). The mission measured how much of
the screen the interface leaves clear, and the tabletop's camera read it, through
a global. It outlived its mission and its resolution: the next one was framed by
the old measurement for up to a second.

- `vr_eye::TableClear` holds the radius with the size of the screen it was measured
  on. The mission measures it and gives it to its camera; a new camera has none.
- `vr_eye::tableShape` is the camera's formula, moved out as it was and tested.
- Measured once a second as before, and at once for a new mission's camera,
  another resolution or an interface laid out again.

Within one mission at one resolution the framing is what it was.

Checked on a PC against the code before phase 2, mc2_19, 480 frames, flat, `-stereo`,
`MC2_VR_PATHS=1` and that with a turned head, on desktop GL and GLES (llvmpipe): the
same game state every frame, and screenshots identical on GLES. So with the tabletop
forced on a desktop, and switched on and off in mid-mission (desktop GL only). Those
runs came before "laid out again" was added, which was only built and unit tested. Not run on a headset, a phone or the Pi.
