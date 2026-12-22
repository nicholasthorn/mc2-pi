# 2026-12-22: a mission load says what came of it (`fix/mission-load-outcome`)

`Mission::load` returned nothing, so both of its callers carried on as if a
refused save had been loaded.

- It now returns a `LoadResult`. Everything but `Loaded` is found out before
  the running mission is torn down, as before.
- Resume (Android): after a refused save the player was left in the mission
  from its start, with its own units. They now get the main menu. The save is
  still removed, so it is not tried again.
- Pause menu: a refused load plays the sound of a refused button, and the
  battle goes on as it did.
- `[RESTORE]` log lines say which mission was loaded, or why not.
- `scripts/smoke.sh --restore` saves and loads a mission, suspends and resumes
  one, and resumes one whose save is refused; CI runs it on `mc2_01`. No smoke run loaded an in-mission save
  before. `MC2_SAVE_AT` and `MC2_LOAD_AT` are the gates it uses.
