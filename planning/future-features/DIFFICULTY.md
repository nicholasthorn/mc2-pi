# Calibrated difficulty for authored campaigns

The user's idea (2026-12-01): authored missions tuned so the autoplay test
lance just wins are a baseline, probably easy for a person; we need a
calibrated way to offer easy (baseline), medium, hard and extreme, perhaps
by scaling the enemy by Battle Value.

## What the engine has

- **A four-level setting**, chosen in the options screen (Green, Regular,
  Veteran, Elite; `options.cfg` `Difficulty` 0 to 3, `prefs.cpp`). It
  scales every shot's damage (`applyDifficultyWeapon`) and was meant to
  scale accuracy (`applyDifficultySkill`), by `[DifficultySettings]` in
  stock `missions/gamesys.fit`:

  | Level | Player | Enemy |
  |---|---|---|
  | 0 Green | 125% | 50% |
  | 1 Regular | 100% | 100% |
  | 2 Veteran | 75% | 125% |
  | 3 Elite | 50% | 150% |

- **A stock bug:** in `Mover::calcAttackChance` (`code/mover.cpp`) the
  enemy branch repeats the player's condition (`getCommanderId() ==
  Commander::home->getId()`), so enemy accuracy never scales; only damage
  does. Fixing it changes Veteran and Elite for the stock campaigns too.
- **Squad alternatives** (`NumAlternatives`, `IndicesOfAlternatives` per
  part, `code/mission.cpp`): a random variant of each squad per run, nudged
  at Veteran and above. Random, not a difficulty knob.
- Every autoplay run so far was at Regular (`minprefs.cfg`: `Difficulty =
  1`).

## Proposal

Two layers, so one campaign serves every player:

1. **Authoring baseline by strength, not tonnage.** Each mission gets an
   enemy budget as a multiple of the player's expected lance, measured by a
   strength number. Battle Value is the tabletop standard, but MC2's
   variants and weapons differ from the tabletop ones, so compute a
   game-side strength from the mech files (armour, weapon damage per
   second at range, speed, heat) next to the price in `scripts/economy.py`,
   and keep the Master Unit List BV of the chassis as a sanity check. The
   builder and economy check report each mission's ratio.
2. **The player's level at run time.** Keep the engine's setting as the
   player-facing choice, and add what it lacks for authored missions: a
   part key such as `MinDifficulty` (a unit appears only at that level or
   above), read where `[PartN]` is loaded. A spec writes it as
   `min_difficulty = "veteran"` on a unit. Then easy is the baseline force,
   and each level up adds the extra units the design names, on top of the
   engine's damage scaling. Optionally fix the accuracy bug (a decision for
   the user: it touches the stock game's balance at Veteran and Elite).

## Calibration

Autoplay is the instrument, because it is repeatable:

- For each mission, run the fixed-step autoplay at levels 0 to 3 (an
  `options.cfg` per run), several free-timing runs each, and record wins,
  time, and the player strength left at the end.
- Baseline (easy) is the force the test lance wins at Regular with margin.
  Each level's extra units are sized so the test lance's margin drops by a
  set step; extreme is where it loses most runs.
- Then a person plays each level once and corrects the steps: the test
  lance fights worse than a person, so its "hard" is a person's "medium".

## First sweep (2026-12-01)

Thorin, every mission at each engine level, one fixed-step autoplay run
each (`-deterministic`, 30 frames a second, up to 1000 s; the test lance
of three or four mechs). Standing / disabled / destroyed are the player's
mechs at the end.

| Mission | 0 Green | 1 Regular | 2 Veteran | 3 Elite |
|---|---|---|---|---|
| th01 Blind the Eye | won 179 s, 3/0/0 | won 253 s, 2/1/0 | lost, 0/2/1 | lost, 0/3/0 |
| th02 Payday | won 222 s, 3/0/0 | won 251 s, 3/0/0 | lost at 93 s, 0/3/0 | lost at 93 s, 0/3/0 |
| th03 The Ruins | won 350 s, 4/0/0 | won 398 s, 3/0/1 | lost, 0/3/1 | lost, 0/3/1 |
| th04 Calenaton | won 92 s, 4/0/0 | won 193 s, 3/1/0 | lost, 0/2/2 | lost, 0/1/3 |
| th05 Trojan Horse | won 177 s, 4/0/0 | won 231 s, 4/0/0 | lost at 123 s, 0/3/1 | lost, 0/4/0 |

What it says:

- **The engine's levels are a cliff, not a ladder.** Every mission wins at
  Green and Regular and loses at Veteran and Elite. The step is the damage
  ratio: Regular 1 : 1; Veteran 0.75 : 1.25, the enemy 1.67 times as strong
  relative to the player in one step; Green 1.25 : 0.5, 0.4 times.
- **Green is a real easy setting:** 15 to 30% faster, nothing lost.
  **Regular is the tuned baseline,** usually one mech lost or disabled.
- The test lance plays worse than a person, so a person may well win at
  Veteran; that is the playtest's question.
- For four calibrated levels the engine's damage step alone is too coarse.
  Options: (a) the planned `MinDifficulty` units, so each level adds a set
  strength (finer, per mission, no engine balance change); (b) a campaign
  that ships its own `[DifficultySettings]` (stock `gamesys.fit` is global,
  so this needs an engine hook to read a campaign's override); (c) both.

Free timing at Green, two runs of each mission (`smoke.sh`): all ten won,
close to the fixed-step times (th01 186 and 190 s, th02 222 and 223 s, th03
322 and 360 s, th04 124 and 161 s, th05 187 and 194 s). Regular in free
timing had already won every mission in the earlier smoke runs. The spread
is small, so one fixed-step run per level is a fair first measure.

Paused here (2026-12-01) until the user's playthrough: next, a strength
number per unit, to size the `MinDifficulty` additions in even steps.

## Open questions

- A strength formula from the mech files, or MUL BV per variant (manual
  data entry, about 30 mechs)?
- Fix the enemy accuracy bug (changes stock Veteran and Elite)?
- Should the player choose per campaign, or is the global options setting
  enough?
