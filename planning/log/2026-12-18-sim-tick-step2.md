# 2026-12-18: the fixed 30 Hz tick, step 2: game speed (item 15)

PR STEP2PR, after step 1 (#313). Game speed from 0.25x to 4x: the tick clock
runs `speed` ticks of game time per second, so every speed plays the same
battle. Set by a button in the control bar's minelayer square (click faster,
right-click or Shift slower, 0.5x to 4x round, as the remaster's), by `]` and
`[` over the whole range (hotkeys 43259 and 43260), or by `MC2_SIM_SPEED` (the
remaster's name) at the mission's start; not saved. Always 1x in
multiplayer, where the button is greyed. The remaster's `sim_speed.h` comes
with its two test cases; our keys and labels are `game_speed.h`, tested.

The user's decision (2026-12-18): flat play runs the tick at any speed but 1x,
and keeps the single pass at 1x until step 3. Switching between the two
mid-mission resets the clock's bank, which also settles step 1's open review
point (a headset session lost and back).

Checked on Linux desktop GL under llvmpipe:

- `-deterministic`, 3000 frames: at 1x the five missions give step 1's
  hashes (mc2_01 `b0a33e94`, mc2_03 `e8e233d2`, mc2_10 `1374d656`, mc2_17
  `34001205`, mc2_24 `69651de8`); at 4x each gives the same hash twice;
  mc2_17 ends lost before 3000 frames there, as it does at 1x in the same
  game time (12000 frames). 2x and 0.25x (two missions, 600 frames): the
  same hash twice.
- Plain runs at 2x (two missions and the three UI walks) pass; the
  multiplayer battle with `MC2_SIM_SPEED=2` passes and stays at 1x.
- The button, the keys and the help text have not been seen or pressed:
  `HARDWARE-TESTS.md`, "The 30 Hz tick, step 2".
