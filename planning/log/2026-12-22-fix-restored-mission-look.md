# 2026-12-22: a restored mission looks as it did (`fix/restored-mission-look`)

Loading an in-mission save, from the pause menu or as the Android resume,
rebuilt the mission without some of what its start does. Each was reproduced
first (saved at turn 20, loaded at turn 40, headless):

- **Sky.** A start accepts skies 1 to 21, a load only 1 to 20, so the five
  tutorials (sky 21) came back under sky 1. One reader now, `Mission::readSky`.
- **Valley fog.** Never read by a load, so `mc2_03` lost its fog. It is read
  from the mission's own file, as a save has none.
- **Baked ground light and shadows.** A pause-menu load released them, and
  they were not baked again, as the bake hung on "gameplay has started", which
  happens once per mission. It now has its own flag. `smoke.sh --restore`
  checks it.
- **Left from the battle before the load** (found by reading): brains queued
  by `setbrain`, wolfman-MC2X's cargo and supply state, and the last mission
  result. `Mission::resetPerMission` clears them for a start and a load.

Not changed: what a script switched on and a save does not hold
(`setinvulnerable`, Omnitech's support overrides), and when the saved
campaign rules are published. Both are in `ARCHITECTURE-REFACTORING.md`,
phase 1.
