# 2026-12-22: the mission keeps its `gamesys.fit` (`refactor/mission-game-system`)

`loadGameSystem` returns the whole `mc2::GameSystem`, and a new or restored
mission keeps it in `Mission::gameSystem`. First readers moved: how far into
trees a unit sees (`team.cpp`) and how near an enemy may be at extraction
(`objective.cpp`). `MaxTreeLOSCellBlock` and `MaxExtractUnitDistance` are gone:
the settings are replaced together when a mission starts or is restored. The
path maps' forest cost comes from it as well. No change in play.
