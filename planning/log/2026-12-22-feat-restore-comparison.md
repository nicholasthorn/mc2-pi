# 2026-12-22: a loaded save plays on as the battle would have (`feat/restore-comparison`)

`MC2_STATE_LOG` writes the mission's gameplay state each tick, and
`scripts/restore_compare.py` compares a battle that saved and went on with the
same ticks after loading that save, field by field. What it found, and fixed,
with no change to what a save holds:

| After a load | Shown by |
| --- | --- |
| Turret and gate controls were not known as such: the list was empty (`mc2_10`: 4 -> 0) | `mc2_10` |
| Every control building could be captured, whatever the save said | the same code |
| A captured sensor building reported to the team it started on | `mc2_10`, 8 buildings |
| A shut-down mech's sensors were on | `mc2_01`, `mc2_10` |
| A unit waiting for its path forgot the order: the save now works out the paths asked for first | the battle of `mc2_19`, 3 units |
| No contacts for up to three ticks, so units and turrets changed targets: the load now scans once | the same battle |
| The table of who sees whom was used before it was filled | found while adding that scan |

The benchmark scenario kept pointers to the units a load replaces and crashed
(only in `-benchscenario` runs); it finds its units again. New and restored
missions now build the control lists with one function, which also stops at the
50 gate controls there is room for: a new mission with more wrote past the list.

Left, each with its reason in `scripts/restore_differences.txt`: effects are not
saved and draw from the same random numbers, so chance goes its own way after a
load; idle turrets are two ticks ahead; gates close their ground three ticks
late; scans come a tick or two apart. One is a bug that needs a saved field:
**the orders a script's state has finished are not saved, so a unit's script
gives them again from the first** (`script.*:ordersDone`).

Compared on x64 desktop GL (llvmpipe), 100 ticks each: `mc2_10` and `mc2_16`
have no other difference; `mc2_01` one, where the camera stood when its intro
began. In the middle of the scripted battle of `mc2_19`, 60 ticks: from 14
ticks after the load on, some units fire at other times and one moves off
earlier. The random numbers probably explain it (not proved).

Script settings (invulnerability, `neverEndingStory`, the salvage, repair,
artillery and deployer overrides) are not saved either: see the table and the
open "Save compatibility decision" in `planning/ARCHITECTURE-REFACTORING.md`.
