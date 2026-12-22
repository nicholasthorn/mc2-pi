# 2026-12-22: forcing the VR render paths leaves text entry alone (`refactor/text-entry-policy`)

The first change of phase 2 (`ARCHITECTURE-REFACTORING.md`). The save, variant
and accept-variant dialogs start with a made-up name ("Save 1") where typing is
slow, and asked `gos_IsVR` whether to. That is also true for `MC2_VR_PATHS=1`,
the diagnostic that draws a flat game the headset's way, so a desktop run
changed how a game is saved.

- `GameOS/include/gos_presentation.h` (new, no GL) takes what the session is,
  a headset, a phone's tabletop or forced paths, and answers one question per
  function: `drawsVRPaths` (what `gos_IsVR` returns, as before) and
  `typingIsSlow`.
- The dialogs decide on a name, asking the new `gos_TypingIsSlow()`. The headset and the phone's
  tabletop behave as they did; a desktop with `MC2_VR_PATHS=1` now gets the
  ordinary dialog (the first save in the list picked, or an empty field).

Every other use of `gos_IsVR` is unchanged, and is listed by what it needs in
the plan.

Checked headless (llvmpipe) with a UI walk that presses Save without typing a
name: with `MC2_VR_PATHS=1` it used to save under a generated name, and now
waits for one as a plain desktop run does. The ordinary walk (type, save, load)
passes on GLES with the paths forced. Not run on a headset or a phone.
