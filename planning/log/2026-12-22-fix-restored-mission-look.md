# 2026-12-22: a restored mission looks as it did (`fix/restored-mission-look`)

Loading an in-mission save, from the pause menu or as the Android resume,
rebuilt the mission without some of what its start does. Each was reproduced
first (saved at turn 20, loaded at turn 40, headless):

- **Sky.** A start accepts skies 1 to 21, a load only 1 to 20, so the five
  tutorials (sky 21) came back under sky 1. One reader now, `Mission::readSky`.
- **Valley fog.** Never read by a load, so `mc2_03` lost its fog.
  `valleyfog::bake` now reads the mission's own file itself, as a save has none.
- **Baked ground light and shadows.** A pause-menu load released them, and
  they were not baked again, as the bake hung on "gameplay has started", which
  happens once per mission. It now has its own flag. `smoke.sh --restore`
  checks it.
- **Left from the battle before the load** (found by reading): brains queued
  by `setbrain`, wolfman-MC2X's cargo and supply state, and the last mission
  result. `Mission::resetPerMission` clears them for a start and a load.
- **Left from another mission.** There is one quick-save slot, so a save can
  be loaded over a different mission. That mission's script settings stayed
  on: an `mc2_01` save loaded in the first tutorial kept the player's units
  invulnerable. `Mission::resetScriptSettings` clears them then (also
  Omnitech's support overrides).

Not changed: a resume still loses those script settings, as a save does not
hold them; and when the saved campaign rules are published. Both are in `ARCHITECTURE-REFACTORING.md`,
phase 1.
