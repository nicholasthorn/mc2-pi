# 2026-12-22: a damaged save is refused before the battle goes (`fix/reject-save-before-teardown`)

`Mission::load` checked a save's version and brain library, then took the
running mission down and trusted the rest. Copies of one valid `mc2_01` save,
each damaged one way and loaded into a battle on the build before this change
(`smoke.sh --restore` keeps the four that differ in kind, and an older save;
the unit tests remove and empty every packet in turn):

| Damage | Before | Now |
| --- | --- | --- |
| Mission settings packet missing | game ends (`STOP`), after the battle was destroyed | refused |
| One pilot's packet missing | the same | refused |
| Object list emptied | the same | refused |
| It names a mission not installed | the same | refused |
| An empty file | game ends (seek past the packets) | refused |
| No end marker | loads, without the saved campaign's AI rule | refused |
| Logistics data that fails its zlib check | loads what came out | refused |
| The file cut short | refused | refused |
| No brain library record (an older save) | loads | loads |

- `mc2::save::checkSave` (`code/savecheck.*`) walks the save as its readers
  will, from the mission settings to `END`: every packet there and of the size
  its reader copies, every zlib packet unpacked, every count within its table
  and equal to what follows it, and the mission, scripts and object types it
  names installed. It is unit-tested on a small save it builds itself.
- The mission settings are read by that check, so `load` applies them and has
  16 `STOP`s fewer. Both callers share it through `openSave`.
- As nothing is touched before the check passes, there is no cursor, progress
  bar, timer or callback to put back after a refusal.
- Resume also refuses a save that is not of the mission named beside it. A
  refused resume shows the main menu and leaves no save for the next start.

- The check describes the save's layout a second time. If it and the readers
  ever part, a load says so (`[RESTORE] ... but checked to ...`) and
  `smoke.sh --restore` fails.

Good saves are still taken: each of `mc2_01`, `mc2_03`, `mc2_10`, `mc2_16`,
`mc2_24` and Omnitech's `cfv2_mission1_escort`, `innersphere13`, `a_0_1` saved
at turn 60 and loaded its own save (x64 desktop GL, llvmpipe).

Not covered: a changed byte in a packet stored raw (units, teams), which has
no checksum; a mission part's own fields; and a terrain or script file that is
there but does not load.
No saved fields were added or changed.
