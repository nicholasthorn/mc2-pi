# 2026-12-18: the fixed 30 Hz tick, step 2: game speed (item 15)

PR #318, after step 1 (#313). Game speed from 0.25x to 4x: the tick clock
runs `speed` ticks of game time per second, so every speed plays the same
battle. Set by a button in the control bar's minelayer square (click faster,
right-click or Shift slower, 0.5x to 4x round, as the remaster's), by `]` and
`[` over the whole range (hotkeys 43261 and 43262), or by `MC2_SIM_SPEED` (the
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

## Found: a frame with no tick drew no objects; step 3a

Building step 2, a screenshot at 0.5x showed frames with no tick drawing
the terrain and bars but no units, trees or buildings: the frame part
clears the texture manager's counts, and on the CPU draw path the objects'
screen vertices are only made in their update. The user's decision
(2026-12-18): step 2 does not merge alone, it ships with step 3's redraw.

Step 3a (`SIM-TICK.md`): each tick records its object update's shape
transforms, with their lighting, and the counts made outside them
(`mclib/draw_replay_log.h`, six unit tests); a frame with no tick replays
them from its own camera, and select boxes and bars follow the camera
(`Appearance::followCamera`). Drawing a paused-style appearance update
instead was set aside: that update moves gestures, dice and the LOD, so the
battle would depend on the frame rate.

Checked on Linux desktop GL under llvmpipe: frames 300 (tick) and 301 (no
tick) of mc2_01 at 0.5x draw the same scene; mc2_03 `-deterministic` at
0.25x and 2x gives step 2's hashes (`7c6cfb83`, `3070a6b2`), so the replay
changes no game state; plain runs of mc2_01 and mc2_03 at 0.5x pass.

## Step 3b: drawing between ticks, flat play on the tick at 1x

Every shape is drawn at its place and heading blended between the last two
ticks by the clock's alpha (`mclib/draw_blend.h`, five unit tests). Node
matrices are kept per turn with the world place in them, so the blend is a
render-only offset onto a drawn copy of each node's matrix
(`TG_ShapeRec::drawToWorld`), which the CPU path, the GPU path's `Render`
and shadows use. The torso and animation frames step at the tick, and bars
stay at the tick's place. Flat play now runs the tick at every speed (the
user's decision for step 3): the single pass, `Mission::simTickOn` and
`gos_SimTickOn` are gone; ABL timers no longer count while the options
screen holds a mission.

## Review and CI fixes

`/simplify`: rigid inverses for the blend offset and the camera moved into
shape space once per shape; the replay log's state is down to the turn and
the depth; the single-pass branches and the `tickMode` parameter are gone
from `Mission::updatePass`; a vehicle's box follows the camera at the water
line. `/code-review high`: a cut that holds the action runs at 1x, since its
clock is timed against voices that play in real time; the gaps it found and
left are listed under step 3b in `SIM-TICK.md`. CI: the replay state is
never destroyed, as the shapes of a static array (`testShape`) forget
themselves at exit after `msl.cpp`'s statics are gone (macOS crashed there);
the legacy-idiom ratchet and the glm convention check pass again
(`blendPose` returns an optional, `speedLabel` uses `std::to_chars`).

A sanitized multiplayer run on CI found a replayed frame reading the
camera's active lights past their live count, after an explosion's light
had gone out and been freed: the replay now takes that list's live count.

## Step 3c: VR every frame

`DoGameLogic` runs every headset frame, as on a flat screen, with the ticks
inside, so the frames between ticks draw the units between them; input is
read on the frames the game runs. `MC2_XR_LOGIC_HZ` and `gos_xr::logicStep`
are gone, and the path worker's default is VR. A frame that comes while the
worker is busy skips the game and redraws (the `/simplify` efficiency
review: without that, the frame after a tick waited for the worker); with a
fixed step it waits instead, so `-deterministic` runs stay repeatable (the
review). The
interface panel redraws at most every 1/30 s. A replayed frame lights its
shapes by the camera's live list (the altitude review). `pi-port` came in
over the ratchet by three C casts; three in `gameosmain.cpp` are
`static_cast` now.
Built and run on Linux desktop GL only; nothing has run on the headset
(`HARDWARE-TESTS.md`, "VR every frame").
