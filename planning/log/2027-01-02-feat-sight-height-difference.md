# 2027-01-02: sight range by height difference, as a setting (`feat/sight-height-difference`)

How far a unit sees comes from `VisualRangeTable` in `gamesys.fit`, and the
row is the looker's height above the map's lowest ground. That is the 1998
game's rule too, and it fits a game with no sight lines: here a hill already
hides what is behind it, so the row rewards being high on the map and not
being above what is looked at. A unit on a plateau sees another on the same
plateau from as far as it sees the plain below.

- `VisualRangeByHeightDifference` (`uc`, `[General]`, 0 unless the file sets
  it) makes the row the looker's height above its target: row 0 on level
  ground and uphill, a row more for each step down. The table, the 256 steps
  between the map's floor and `UserMax`, the scout's bonus and the sight line
  traced afterwards are as before.
- A target under the map's floor (a point given with no height) counts as on
  the floor, so the new rule never gives a longer range than the old one
  would from the same spot.
- `mc2::visualRangeRow` (`code/gamesystem.*`) is the one place the row is
  worked out; `GameObject::lineOfSight` and the two loops of
  `Team::teamLineOfSight` (movers, lookout towers) had a copy each. With the
  setting off the arithmetic is the old code's, so a deterministic run is
  unchanged.
- Stock and Omnitech do not set it and play as before. The MC1 import's rules
  layer (private `mc2-campaigns`, `tools/mc1-import/mc1_rules.py`) sets it,
  at the user's request (2027-01-02): MC1's range on level ground, MC1's own
  table for each level a looker is above its target, no other cap.

Checked: unit tests (`test_gamesystem.cpp`: the setting read and left out,
both rules, a flat map), `scripts/check.sh` on Linux x64 desktop GL. Not
played on the headset; the other three configurations are CI's.
