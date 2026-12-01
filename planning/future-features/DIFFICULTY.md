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

## Open questions

- A strength formula from the mech files, or MUL BV per variant (manual
  data entry, about 30 mechs)?
- Fix the enemy accuracy bug (changes stock Veteran and Elite)?
- Should the player choose per campaign, or is the global options setting
  enough?
