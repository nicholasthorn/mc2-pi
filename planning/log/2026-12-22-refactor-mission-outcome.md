# 2026-12-22: a mission's outcome as plain values (`refactor/mission-outcome`)

First two steps of phase 1B in `ARCHITECTURE-REFACTORING.md`. Winning a
campaign mission read the battle, paid for it and rebuilt the roster in one
loop over live units. `captureMissionOutcome` (`code/missionoutcome.h`) now
reads the battle once into plain values, and `LogisticsData::settleMission`
moves the campaign on from those alone. Pay, roster, pilots and saves are as
before.

Reading no longer changes anything: a pilot's new skills were worked out on the
live pilot, so doing it twice would have taught them twice.
Settling needs nothing from the battle either: the pictures of what a pilot
killed, which do, are a step of their own (`showKills`) before pilot review.

Checked against the old code with a throwaway build that settled each win both
ways from the same saved campaign, for mc2_01 and a hard mc2_02 (a lost 'Mech,
a dead and a wounded pilot, four objectives paid): the campaign saves are the
same byte for byte.

Still open: nothing yet stops the same outcome being settled twice, the
player's own choices (salvage, promotion) are not separated from it, and a
unit has no campaign ID.
