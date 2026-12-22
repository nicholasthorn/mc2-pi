# 2026-12-22: one reader of `gamesys.fit` (`refactor/shared-game-system`)

`Mission::init` and `Mission::load` each read `gamesys.fit` with their own copy
of the code, and the copy in `load` had fallen behind: it did not read
`MaxTreeLOSBlock` or `MaxUnitExtractDistance`.

- `mc2::readGameSystem` (`code/gamesystem.*`) reads the settings and their
  defaults into a struct, without the game's globals, so it is unit-tested.
  `loadGameSystem` (`code/mission.cpp`) applies them and loads the component
  list, difficulty and movers' settings; both paths call it.
- No bug in play is fixed: a restore always runs over a mission that has just
  read the same file, so it had the right values by luck.
