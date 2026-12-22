# 2026-12-22: a mission load says what came of it (`fix/mission-load-outcome`)

`Mission::load` returned nothing, so both of its callers carried on as if a
refused save had been loaded.

- It now returns whether it loaded. A save is checked before anything is
  touched, so a refused one needs nothing put back.
- Resume (Android): the save was only checked for its version before its
  mission started; one refused for its AI brains left the player in the
  mission from its start, with its own units. The whole check
  (`Mission::saveRefused`) now comes first, and a refused save starts the game
  at the main menu. It is still removed, so it is not tried again.
- Pause menu: a refused load plays the sound of a refused button, and the
  battle goes on as it did.
- `[RESTORE]` log lines say which mission was loaded, or why not.
- `scripts/smoke.sh --restore` saves and loads a mission, resumes it, and
  starts with a resume save that is refused; CI runs it on `mc2_01`. No smoke
  run loaded an in-mission save before. `MC2_SAVE_AT` and `MC2_LOAD_AT` are
  the gates it uses.
