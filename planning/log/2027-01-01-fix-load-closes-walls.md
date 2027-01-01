# 2027-01-01: a loaded battle shuts its walls again (`fix/load-closes-walls`)

**Problem.** After a quick-load, units stopped at walls and stood there. On
the Quest, in a converted MechCommander 1 mission (`m1_0504`, 401 wall areas),
9,785 of 10,814 cell path searches failed after a load, against 3 of 1,070
before any load.

**Cause.** An original engine fault. When a mission starts, each standing
wall shuts its areas of the long-route map (`ObjectManager`, `closeSubAreas`).
A save keeps that map, but reading it opens every area that is not off the
map (`GlobalMap::init`), and nothing shut the walls again; gates were done on
2026-12-28. So a loaded battle planned long routes through walls, and the cell
search on each such step found no way. Stock maps have few wall areas, which
is why it went unseen; neither remaster has a fix.

**Fix.** `code/objmgr.cpp`: a wall that is loaded standing shuts its areas, as
at mission start.

**Verified.** Linux x64 desktop GL, headless: the Quest's quick save of
`m1_0504` with every player unit ordered across the map (a temporary order,
not in the change) made 826 searches with 809 failures before, and 24 with
none after. `scripts/check.sh` and the stock `smoke.sh --restore` runs are in
the PR. Not built here: Windows, arm64, the Quest APK. Renderer untouched.
