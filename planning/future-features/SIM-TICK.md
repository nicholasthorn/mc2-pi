# A fixed 30 Hz simulation tick, and game speed

Status: spec, nothing built (2026-12-18). Item 15 of `REMASTER-ALIGNMENT.md`:
"Fixed 30 Hz simulation tick with 0.25x to 4x speed. We already have a fixed
step for `-bench`, the VR path worker and multiplayer's game step; all three
must keep working on it." One open question for the user, at the end.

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
| `-bench`, `-deterministic` | every frame, fixed `1.0f / 30.0f` (`gos_GetFixedFrameLength`) | `+= frameLength`, so fixed |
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
  below 10 fps the game slows down rather than jump. `defer()` hands back ticks
  a frame had no time for, and `alpha()` is how far into the next tick the
  frame is, for drawing.
- **The update in two parts** (`Mission::updatePass`, `code/mission_update.cpp`):
  a frame part (dev keys, interface, camera, terrain geometry) with the frame's
  own length, and a sim part (mission clock, ABL timers, path manager, objects,
  sensors, collisions, brains, end of mission) with the tick's. The first tick
  of a frame runs both; further ticks run the sim part alone.
- **Drawing between ticks:** `ObjectManager->setPresentationAlpha(alpha)` draws
  units between their last two tick positions, so motion is smooth at any frame
  rate.
- **Speed:** `MC2_SIM_SPEED` (0.25 to 4) seeds it; a HUD button
  (`ControlGui::renderSimSpeedButton`) cycles it in a mission. Multiplayer is
  always 1x (`code/sim_speed.h`).

## Design

Built in three steps, each its own PR, each leaving every path working.

### Step 1: the clock, and fixed game time

- Take `sim_tick_clock.h` as it is, as item 14 took the pure-logic headers (MIT
  under their `LICENSES.md`), with its unit test.
- GameOS's loop asks the clock how many ticks are due and runs `DoGameLogic`
  that many times, where it now runs it once. This replaces VR's `logic_wait`
  test, and `MC2_XR_LOGIC_HZ` goes (the tick is the rate).
- In a tick, `frameLength` is the tick, and `scenarioTime` and the held-cut
  clock (`heldTime`) add the tick, not the wall clock.
- Input is read once per frame and goes to that frame's first tick. Later ticks
  of the same frame see no new presses, so a click is not counted twice.
- `-bench` and `-deterministic` become exactly one tick per frame, whatever the
  real time. Their fixed step today is `1.0f / 30.0f` (bits `0x3D088889`), one
  ulp from the remaster's tick. Take the remaster's: `[STATEHASH]` baselines
  change once, in this PR, and say so.
- The path worker keeps working through the clock: a tick held back
  (`gos_GameStepHeldBack`) is deferred, not lost, and runs once the worker is
  done.
- Multiplayer needs nothing new: each process ticks in real time, and the host
  sends once per tick instead of once per frame. The 2001 code's timers on
  either side were never matched.
- A mission loaded from a save, or resumed on Android, starts with an empty
  bank.

### Step 2: game speed

- 0.25x, 0.5x, 1x, 2x and 4x. Seeded from `MC2_SIM_SPEED` as in the remaster;
  not saved in `options.cfg` (each mission starts at 1x).
- A HUD button in the mission control bar, as in the remaster. On the Quest and
  a phone it is reached with the pointer ray or a touch, like the other bar
  buttons, at the bar's size. Two keys, chosen from the unbound keys in the
  hotkey table when built.
- Always 1x in multiplayer, and the button says so.
- Sound, voices and movies play in real time. Cuts that hold the action
  (`actionHeld`) hold it at any speed.

### Step 3: frame part and sim part, and drawing between ticks

Split `Mission::update` along the remaster's line, so the camera, the interface
and terrain geometry update every frame, and the sim part runs once per tick.
Draw units between ticks with the remaster's alpha. This is what makes a
60 Hz or 144 Hz screen look as smooth as it does today. It also fixes the
interface timers that add `frameLength` while drawing (`controlgui.cpp`,
`gametacmap.cpp`, `forcegroupbar.cpp`, `mechicon.cpp`, listed in
`LOGIC-RENDER-SPLIT.md`), which run too fast in VR now.

`LOGIC-RENDER-SPLIT.md` lists what reads what across this line (the TGL pools,
picking, the mesh list); the frame part has to keep to it.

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

- **Unit:** the clock (the remaster's test), and the input rule (one frame,
  three ticks, one press counted once).
- **CI:** smoke, deterministic smoke on both renderers, and the multiplayer
  battles (`scripts/ci_multiplayer.sh`) run on each PR of steps 1 and 3 (label
  `smoke`).
- **Path worker:** a desktop run with `MC2_PATH_WORKER=1`, `-deterministic`,
  twice, with the same `[STATEHASH]`.
- **Headset** (`HARDWARE-TESTS.md`): frame rate and step frames against today's
  bench, a click and a held key in VR, and the speed button by ray. On a Pi:
  a big battle at 1x and 4x.

## Open question

**Flat play before step 3.** With only step 1, flat play would update at
30 Hz: on a 60 Hz or faster screen the camera and units would move in 30 Hz
steps, as they do on the Quest today. Either:

- **(recommended) wait:** step 1 switches on the tick for VR, `-bench` and
  `-deterministic` only; flat play keeps its frame step until step 3 makes it
  smooth, then switches. Nothing looks worse at any point, and the flat code
  path stays for one more PR.
- **switch now:** every path ticks from step 1, which is simpler and makes flat
  play deterministic at once, but desktop play looks less smooth until step 3
  lands.
