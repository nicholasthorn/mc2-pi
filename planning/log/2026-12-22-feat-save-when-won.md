# 2026-12-22: a win is saved when it is counted (`feat/save-when-won`)

The campaign's autosave was written only after salvage and pilot review. Closing
the game on those screens, as Android can do to an app in the background, lost
the win: the mission had to be played again. `MissionResults::begin` now saves
too, and `end` saves again over it with the player's choices. Same file
("after_mission_..."), same format.

Decided by the user: a game closed on those screens keeps the win, its pay, the
'Mechs and the pilots' new skills, but not what was still to be chosen, the
salvage and a promotion's specialty.

`smoke.sh` has a fourth walk that wins mc2_01, closes on pilot review and looks
for the win in the autosave; it failed before the change.
