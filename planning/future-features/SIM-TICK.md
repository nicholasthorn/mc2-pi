# A fixed 30 Hz simulation tick, and game speed

Status: landed. Step 1 in PR #313 (2026-12-18); steps 2 and 3 (3a, 3b, 3c)
in PR #318 (2026-12-19, one PR by the user's decision); step 4 in PR #337. Not yet checked on the
headset (`HARDWARE-TESTS.md`). Its one question is decided (end). Item 15 of `REMASTER-ALIGNMENT.md`:
"Fixed 30 Hz simulation tick with 0.25x to 4x speed. We already have a fixed
step for `-bench`, the VR path worker and multiplayer's game step; all three
must keep working on it."

## Why

The game's results depend on its frame rate. Each update moves units, timers
and animations by the measured frame length, so a battle played at 20 fps on
a Pi does not play out as the same battle at 144 fps on a PC. Even its two
clocks disagree: `frameLength` is the frame's length (capped at 0.25 s), while
mission time (`scenarioTime`, which scripts read) follows the wall clock.

A fixed tick makes one update always 1/30 s of game time. Speed then becomes
how often ticks run, never how long one is, so 0.25x and 4x play out the same
battle as 1x, only slower or faster.

## What we have today

| Path | Game step | Mission time |
|---|---|---|
| Flat (desktop, Pi, phone without VR) | every frame, `frameLength = 1 / frameRate`, at most 0.25 s (`code/mechcmd2.cpp`) | wall clock (`timeGetTime`, `code/mission.cpp`) |
| `-bench`, `-deterministic` | fixed `1.0f / 30.0f` (`gos_GetFixedFrameLength`): every frame on a flat screen; in VR at 30 Hz of wall clock, as below | `+= frameLength`, so fixed |
| VR (Quest) | all of `DoGameLogic` at `MC2_XR_LOGIC_HZ` (default 30) while the headset draws every frame; `frameLength` is the time since the last step (`gameosmain.cpp`) | wall clock |
| VR path worker | path-finding runs between steps on a worker; while it is busy the next step waits a frame or two (`gos_GameStepHeldBack`, `code/movemgr.cpp`) | as VR |
| Multiplayer | each process steps as above; the host sends its chunk batches once per step (`code/netsession.h`). Not lockstep: the processes need not match bit for bit (`NETWORKING.md`) | as its platform |

VR already has a 30 Hz step, but not a fixed one: a late step gets a longer
`frameLength`. Input is read only on frames that step (`VR-TABLETOP.md`, "Input
sampling at 30 Hz").

## What the remaster does (pinned `c5bc87466`)

- **The clock** (`code/sim_tick_clock.h`, about 50 lines, pure): `TickClock`
  banks real time times speed, and `advance()` returns how many whole ticks to
  run now; the rest stays banked. A tick is `kTickSecondsF`, float bits
  `0x3D088888` (`1000.0f / 30.0f / 1000.0f`). At most 3 ticks a frame at 1x
  (`ceil(3 x speed)` above 1x), and a frame longer than 0.1 s counts as 0.1 s:
  below 10 fps the game slows down rather than jump. `alpha()` is how far into
  the next tick the frame is, for drawing.
- **The tick loop is inside `Mission::update`** (`code/mission_update.cpp`), not
  in the platform loop: `DoGameLogic` still runs once a frame. The clock is a
  static there, and each tick calls `updatePass(tickMode, tick == 0, ...)`.
  `updatePass` has a frame part (dev keys, interface, camera, terrain geometry)
  with the frame's own length, and a sim part (mission clock, ABL timers, path
  manager, objects, sensors, collisions, brains, end of mission) with the
  tick's. The first tick of a frame runs both; further ticks run the sim part
  alone; a frame with no tick due runs the frame part alone. `timerManager`
  moved into the sim part.
- **A catch-up budget:** once 8 ms of a frame have gone on ticks
  (`kCatchUpBudgetSeconds`), the rest are handed back with `defer()` and run
  next frame.
- **Drawing between ticks:** `ObjectManager->setPresentationAlpha(alpha)` draws
  units between their last two tick positions, so motion is smooth at any frame
  rate.
- **Speed:** `MC2_SIM_SPEED` (0.25 to 4) seeds it. In a mission an ImGui button
  in the LAYMINES square cycles 0.5, 1, 2, 4 and back to 0.5, and the zoom keys
  (`+`, `-`) step it between 0.5 and 4, so 0.25 is reached only from the
  environment. Multiplayer is always 1x (`code/sim_speed.h`).

## Design

Built in three steps, each its own PR, each leaving every path working. As in
the remaster, the tick loop goes inside `Mission::update`, and `DoGameLogic`
keeps running once a frame (in VR, once a game step, as today). Running all of
`DoGameLogic` once per tick would not work: input is sampled once a frame, so
every tick of a frame would see the same click and mouse motion
(`mclib/userinput.cpp`); `soundSystem->update` would run at game speed; and the
menus, the overlay and `finishWorker` would run once per tick for nothing.

### Step 1: the clock, the two parts of the update, fixed game time

*Built (PR #313).* As below, with these choices: the loop's
rules are a pure template, `code/sim_tick_loop.h`, tested with a fake host;
`DoGameLogic` keeps its own `finishWorker` too, so the frame part never runs
beside the worker; the worker gets each tick's paths between ticks; the dev
slow-motion key is a game speed on the tick; the state hash stays where
`BenchDirector` takes it, at the start of the frame part, which is the state
the frame's last tick left. `[STATEHASH]` with `-deterministic`, 3000 frames,
desktop GL, before and after: mc2_01 `b0a33e94` (unchanged), mc2_03
`e4ca5554` to `e8e233d2`, mc2_10 `491f3139` to `1374d656`, mc2_17 `7b74b929`
to `34001205`, mc2_24 `d64fead2` to `69651de8`; GLES the same, before and
after.
With the tick forced off and the old step's bits (a local check, not in
the code), the branch gives the old hashes on all five: the flat pass is
unchanged. The ABL timers stay in `DoGameLogic` in flat play, so they still
run while the options screen is up; on the tick they count once a tick. In
VR the update after a mission's first banks at most one tick, as the step
before it may have been the load.

- Take `sim_tick_clock.h` as it is, as item 14 took the pure-logic headers (MIT
  under their `LICENSES.md`), with its unit test.
- Split `Mission::update` into the frame part and the sim part along the
  remaster's line (`updatePass`), and run 0 to N ticks of the sim part per
  update. Move `timerManager->update()` (`code/mechcmd2.cpp`) into the sim part.
  The frame part keeps the frame's length; in a tick `frameLength` is the tick,
  and `scenarioTime` and `heldTime` add the tick, not the wall clock.
- Input then reaches the interface once a frame by construction, as the
  interface is in the frame part.
- **Fixed step:** `-bench` and `-deterministic` feed the clock a fixed frame
  time instead of the measured one: 1/30 s on a flat screen (one tick a frame,
  as today), and the display period in VR (30 ticks for 72 headset frames, so
  the Quest bench keeps today's load). Their step today is `1.0f / 30.0f` (bits
  `0x3D088889`), one ulp from the remaster's tick. Take the remaster's:
  `[STATEHASH]` baselines change once, in this PR, and say so.
- **The path worker:** `finishWorker` moves to the start of each tick. Before
  each tick of a frame, a worker still busy defers the rest of the frame's
  ticks (`defer()`), so the frame draws and they run later; under a fixed step
  the tick waits for the worker instead, so runs stay identical. The catch-up
  budget defers the same way, and also only without a fixed step.
- **VR:** `DoGameLogic` keeps its 30 Hz cadence for now, so input, the interface
  and the HUD behave as today, and the ticks inside it are exact. A step may
  then run 0, 1 or 2 ticks. `MC2_XR_LOGIC_HZ` stays until step 3: its `0` (step
  every headset frame) and the path worker's default (`gos_PathsOnWorker`,
  on when `logicStep() > 0`) depend on it.
- **Counting:** `-autoexit` and `-suspendexit` keep counting drawn frames,
  which equal ticks only under a fixed step on a flat screen. The bench CSV
  gains a `ticks` column, and its state hash is the last tick's.
- **Multiplayer** needs nothing new: each process ticks in real time and the
  host sends its batches once per update, as now. Below 10 fps one process's
  game slows while the other's does not; today both keep to the wall clock.
- A mission loaded from a save, or resumed on Android, starts with an empty
  bank. The dev slow-motion key (`forcedFrameRate`, `mission.cpp`) divides
  `frameLength`; it becomes a speed instead, or goes.

### Step 2: game speed

*Built (PR #318).* As below, with these choices. In flat play the tick
runs at any speed but 1x (the user's decision, 2026-12-18): 1x keeps the
single pass exactly, and until step 3 units at 0.5x and 0.25x move in visible
steps. Moving between the single pass and the tick, mid-mission, resets the
clock's bank (at most a tick from the frame that switched); this also covers
a headset session lost and back, step 1's open review point. The button is a
`ControlButton` on the stock art's empty frame below the minelayer's (rows
800 wide and up; the 640 layout's art has none, so it has no button), in the
minelayer's square whenever no minelayer, salvage, repair or tower unit is
selected and MC2X's Formation button is not there; its label is the speed.
Click: faster, round from 4x to 0.5x (the remaster's cycle); right-click or
Shift and click: slower. The keys are `]` faster and `[` slower, over the
whole range, stopping at the ends (`code/game_speed.h`, tested); hotkeys
43261 and 43262 after the alpha strike key. A change says "Game speed 2x" in
the message lines (as a group key's line, it replaces the last such line);
in multiplayer the button is greyed and a click or key says it stays at 1x.
`[SIM-SPEED]` log lines record each change. The ABL timers follow the same
rule as the update: in `DoGameLogic` in flat play at 1x, once a tick
otherwise.

- 0.25x, 0.5x, 1x, 2x and 4x, seeded from `MC2_SIM_SPEED` as in the remaster;
  not saved in `options.cfg` (each mission starts at 1x).
- A button in the mission control bar cycles 0.5x to 4x, as the remaster's;
  on the Quest and a phone it is reached with the pointer ray or a touch, like
  the other bar buttons, at the bar's size. Two keys step it over the whole
  range, 0.25x included; the remaster's are the zoom keys, which zoom here, so
  ours come from the unbound keys in the hotkey table.
- Always 1x in multiplayer, and the button says so.
- Sound, voices and movies play in real time: `soundSystem->update` stays in
  the frame part. Cuts that hold the action (`actionHeld`) hold it at any
  speed.

### Step 3: drawing between ticks, and VR

**Found building step 2 (2026-12-18): a frame with no tick draws no
objects.** The frame part clears the texture manager's reservations
(`clearArrays`), and only the objects' game update counts them again
(`addTriangle` while transforming); on the CPU draw path (flat play) the
objects' screen vertices are also made there, and the TGL pools are reset
after each render. So a frame that runs no tick shows the terrain and the
bars, and no units, buildings, trees or shots (screenshot, 0.5x). On a
60 Hz screen that is most frames below 1x, and on a 144 Hz screen some at
2x and 4x. In VR a game step always banks a tick (it comes at 30 Hz of wall
clock), except under `-bench`, whose fixed step can bank none on a step:
unchecked whether VR's GPU mesh path loses its meshes there too
(`rsManager` is reset by `clearArrays`). The user's decision: step 2 does not
merge alone; it ships with the redraw below.

**Why not draw such a frame as a paused one** (`updateAppearancesOnly`):
the appearance update is part of the game. A mech's speed comes from its
gesture and frame; gesture transitions, `oncePerFrame`, jump velocity,
weapon node recycling and a destroyed mech's dice all live in
`Mech3DAppearance::update`, and even a call with `frameLength` 0 can move a
pending transition. Node matrices, which the game reads for weapon, hit and
line-of-sight positions, are cached per `turn`. `recalcBounds` swaps the LOD
and moves `inView`, which withdrawal and the node getters read. Weapon bolts
count their triangles in their own update.

Built in three parts, each leaving every path working:

- **3a, the redraw at the tick pose (with step 2, one PR).** *Built.* Each
  tick records what its object update drew, in order
  (`mclib/draw_replay_log.h`, tested; the engine side at the top of
  `msl.cpp`): every outermost shape transform
  (`TG_MultiShape::TransformMultiShape`) with the lighting it ran under (the
  light list, lights 0 and 1, the haze factor), and every texture manager
  count made outside one (weapon bolts, icons, craters). A frame with no
  tick replays it from its own camera, after the frame part, and moves the
  select boxes and bars with the camera (`Appearance::followCamera`). No
  `update`, effects, dice, LOD or `inView` run; node matrices are kept per
  `turn`, so the game reads the same pose. A shape that is destroyed leaves
  the record. Checked: frames 300 (tick) and 301 (no tick) at 0.5x draw the
  same units, trees and buildings; mc2_03's `-deterministic` hashes at 0.25x
  (the replay on 3 frames of 4) and 2x are step 2's.
- **3b, drawing between ticks.** *Built.* Every shape is drawn at its place
  and heading blended between the last two ticks by the clock's alpha
  (`mclib/draw_blend.h`, tested: the shorter way round, and a step over 64
  units, a jump, is not slid), on tick frames and replayed ones alike, and
  the game's pose untouched: node matrices are cached per `turn` with the shape's world
  place in them (`msl.cpp`), so the blend is a render-only offset, the
  blended place times the inverse of the tick's, applied to a drawn copy of
  each node's matrix that the GPU path (`TG_Shape::Render`) and shadows use
  too; a mod's model drawn in a shape's place takes the shape's blend. The torso and the
  animation frame step at the tick; bars and select boxes stay at the
  tick's place (up to a tick ahead of the unit). Flat play is on the tick at
  every speed now (the user's decision, "Decided" below): the single pass,
  `Mission::simTickOn` and `gos_SimTickOn` are gone, and the ABL timers no
  longer count while the options screen holds the mission. Checked: the five
  missions' `-deterministic` hashes are step 1's; a cut that holds the action
  runs at 1x, as its clock is timed against voices in real time; plain flat runs at 1x and
  the UI walks pass, and the multiplayer battle passes; whether it looks
  smooth needs a display (`HARDWARE-TESTS.md`).
  Known gaps after 3b (the branch review, 2026-12-18), for later:
  - weapon bolts, effects, bars and select boxes stay at the tick, up to a
    tick ahead of the drawn unit; a select box is moved by the projection of
    the object's position, which can differ from the point its appearance
    projected (a building drawn at an offset);
  - a shape made new on the tick (an LOD switch) has no earlier pose, so its
    unit is drawn at the tick for that tick;
  - the haze replayed is the tick's, not this frame's camera's;
  - objects in terrain blocks that a frame with no tick brings into view
    wait for the next tick;
  - a frame that defers ticks (the catch-up budget) draws at alpha 1;
  - a speed off the steps (`MC2_SIM_SPEED=3`) steps differently on the
    button and on the keys.
- **3c, VR every frame.** *Built.* `DoGameLogic` runs every headset frame,
  as on a flat screen: the frame part every frame, the ticks inside, and the
  frames between ticks draw the units between them (3a, 3b).
  `MC2_XR_LOGIC_HZ` and `gos_xr::logicStep` are gone; the path worker's
  default is VR (`gos_xr::active`). A frame that comes while the worker is
  still on the last tick's paths skips the game, as frames between steps
  did, and draws the last frame's lists from the new head pose:
  `DoGameLogic` waits for the worker first, so without the skip the next
  frame would hold for it. A fixed step (`-bench`, `-deterministic`) never
  skips: it waits, so a run plays the same ticks whatever the worker's timing.
  The interface panel is due at most once a tick's
  time (1/30 s) whatever the game speed (at 4x a tick runs on nearly every
  headset frame), so its cost stays as it was.
  The interface timers that add `frameLength` while drawing now see the
  frame's length. To measure on the headset: the frame rate against step
  2's bench (every frame now transforms the units the replay draws), a
  click and a held key, the speed button by ray.

### Step 4: the rest drawn between ticks

*Built* (2026-12-19, after step 3 landed). What 3b left at the tick:

- **Nodes: animation frames, torso and turret turns.** Each node's place in
  its shape (`localShapeToWorld`, rigid) blends between the last two ticks
  as the whole shape does (`mc2::sim::blendNode`, tested). Each node keeps
  its matrix from the tick before (`TG_ShapeRec::drawPrevLocal`, taken in
  `TransformMultiShape` as a tick is about to compute it anew); a node that
  did not move, or a shape not transformed on the last tick, is drawn at the
  tick, and a shape that did not move takes no blend at all. The matrices
  are rigid (a shape's scale is on its vertices), so a blended node finds
  its back-face point through a rigid inverse. The game's node matrices are
  untouched.
- **Shots in flight** (not beams) are drawn between their head's last two
  places (`blendShift`, tested; no jump limit, as a shot never jumps), with
  the effect drawn at the head (a PPC's glow, a missile's smoke). A shot
  made on this tick is drawn at the tick. Missile models are shapes, already
  blended. Beams stay at the tick: from the gun to the hit, both on units,
  which move far less in a tick than a shot does.
- **The camera's follow target.** The camera follows a unit
  (`GameCamera::update`) in the frame part, before the frame's ticks, so its
  target is a tick behind on a frame that runs one. It now follows where the
  unit will be drawn: its shape's last tick's place, carried on by the
  frame's alpha plus its ticks still to run (`followShift`, tested;
  `Appearance::drawnShift`, mechs and vehicles). At a steady speed that is
  exactly the drawn place; a jump is followed at the tick. The camera's
  place feeds `inView`, so a run that follows a unit can differ from today's
  at the view's edge; `-bench` and `-deterministic` follow nothing.

Still at the tick, and why:

- effects that are not a shot's (explosions, smoke, jump jets): particle
  systems run on the tick and draw what they hold; most move slowly;
- bars and select boxes on a frame with a tick: they lag a moving unit by
  up to a tick's step;
- a missile's trail puffs are placed on the tick.
- the nodes of a mod's model drawn in a shape's place (MC2X): the model
  takes the shape's whole blend, its limbs step at the tick;
- the camera's look-ahead counts the ticks due: on a frame whose ticks a
  busy path worker defers, it leads the unit for that frame.

What 3b left for later (now step 4): animation frames stepped at the tick
(the engine samples whole frames, `msl.cpp`), effects and the camera's
follow target moved at the tick.

- Draw units between ticks with the remaster's alpha, so a 60 Hz or 144 Hz
  screen looks as smooth as today when the sim runs at 30 Hz.
- In VR, run `DoGameLogic` every headset frame, with the frame part every frame
  and the ticks inside; `MC2_XR_LOGIC_HZ` goes, and the path worker's default
  becomes `gos_IsVR()`. The VR HUD rests on frames that do not step today
  (`gos_xr::hudFrame(run_logic)`): pass it "the interface changed", and measure
  its cost on the headset.
- This also fixes the interface timers that add `frameLength` while drawing
  (`controlgui.cpp`, `gametacmap.cpp`, `forcegroupbar.cpp`, `mechicon.cpp`,
  listed in `LOGIC-RENDER-SPLIT.md`), which run too fast in VR now.

`LOGIC-RENDER-SPLIT.md` lists what reads what across the frame and sim line (the
TGL pools, picking, the mesh list); both parts have to keep to it.

## Behaviour that changes

- **Below 10 fps the game slows down** with the frame rate, where today mission
  time keeps to the wall clock and units take bigger steps. A Pi 4 in a big
  battle can get there.
- **Scripts see one clock:** ABL timers count down by `frameLength`
  (`mclib/timing.h`), while `getTime` and mission time follow the wall clock,
  so today the two drift apart when frames are slow or capped. With the tick,
  both are 1/30 s per tick: a 60 s timer is 1,800 ticks at any frame rate.
- **Results stop depending on frame rate**, except through input timing and
  sound, which feeds the RNG in a played game (why `-deterministic` turns sound
  off).
- **A battle may play out differently from today's,** as everything moves in
  1/30 s steps where it moved in frame-length ones. Nothing here is "Kept as
  shipped" (`PROGRESS.md`); the five smoke missions must still finish, and
  their `[STATEHASH]`, deterministic under the new tick, becomes the baseline.

## Checks

- **Unit:** the clock (the remaster's test), and the tick loop's rules: a
  frame with three ticks due runs the frame part once and the sim part three
  times; a busy worker defers the rest without a fixed step and waits with one.
- **CI:** smoke, deterministic smoke on both renderers, and the multiplayer
  battles (`scripts/ci_multiplayer.sh`) run on each PR of steps 1 and 3 (label
  `smoke`).
- **Path worker:** a desktop run with `MC2_PATH_WORKER=1`, `-deterministic`,
  twice, with the same `[STATEHASH]`.
- **Headset** (`HARDWARE-TESTS.md`): frame rate and step frames against today's
  bench, a click and a held key in VR, and the speed button by ray. On a Pi:
  a big battle at 1x and 4x.

## Decided

**Flat play waits for step 3** (the user, 2026-12-18). Step 1 turns the tick on
for VR, `-bench` and `-deterministic` only; flat play keeps today's single pass
(`tickMode` off) until step 3 draws units between ticks, then switches. Nothing
looks worse at any point; the old pass stays until then. The other choice was
to tick everywhere from step 1, with units on fast screens moving in 30 Hz
steps until step 3.
