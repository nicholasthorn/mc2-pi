# 2026-12-22: Ctrl+arrow in the desktop's VR test mode (`refactor/desktop-vr-stick`)

`MC2_VR_PATHS=1` draws a desktop game the way a headset's is drawn, to test it
without one. It also took over Ctrl+arrow for the VR stick's panning, though that
player sits at a keyboard. The user decided (phase 2, "Diagnostic controls",
`ARCHITECTURE-REFACTORING.md`): it keeps the tracked view, the drag box on the
ground and what scripts see as `isVR`, and drops the panning, so Ctrl+arrow turns
the light as on any desktop.

The Quest and the phone's tabletop pan as before. Unit tested for each of them;
nothing was run on a device.
