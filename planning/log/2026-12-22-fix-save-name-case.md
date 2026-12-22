# 2026-12-22: saves are found as they are spelled (`fix/save-name-case`)

Left over from `fix/one-file-lookup`. On a disk that tells capitals apart
(Linux), two things went wrong. Both were reproduced there first:

- **A save the player names** keeps its capitals ("Save 1.fit"), but some
  readers lowered the name: the load and save dialogs showed no details for it,
  Delete did nothing, and the Single Mission list, made from the campaign
  saves, left it out. They now ask for the name as it is spelled, and Delete
  takes the save spelled as in the box before one that differs only in case,
  and none when the box names no save (it took the last one picked).
- **The save folder** was lowered with the name. With capitals in the path of
  the player's home folder, the save after each mission was silently not
  written, and an in-mission save ended the game ("Unable to write height
  packet"). `FullPathFileName::init`, `File::open`, `findFile` and the ABL
  file opener now leave `savePath` as it is and lower only what follows
  (`foldedPart`, `mclib/paths.h`).

The saves the game names itself (`after_mission_...`, `aftergame`,
`resume.ims`, `testgame.ims`) stay lower case, so they are still found and
replace those of older versions. Smoke's config folders and campaign saves have
capitals now, and UI walk 1 checks its save's details and deletes it.
