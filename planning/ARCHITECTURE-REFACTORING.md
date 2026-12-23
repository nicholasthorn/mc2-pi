# Phased refactoring plan for MC2

## Handoff for the next contributor

Reviewed 2026-12-22 against `pi-port` at `e85769f0f`. Use
[ARCHITECTURE.md](../ARCHITECTURE.md) for the design principles. A tick
records a completed task on the merged branch. The evidence below gives
the limits of verification. Check the current PR and [branch log](log/README.md)
before taking an item, especially when working in parallel.

### Completed on pi-port

| Phase | Merged result | Evidence |
| --- | --- | --- |
| 0 | Stock mission baseline, campaign save/load walk and synthetic fixtures | Two 600-frame `mc2_01` runs and an 11-screen walk passed on the earlier baseline. Repeat on the build under test. |
| 1 | Shared settings, save checks before teardown and optional script state | Damaged-save and legacy controls, restore/resume smoke coverage and tick comparisons. Production equivalence remains open. |
| 2 | Separate render and control policies, per-camera view and explicit tabletop clearance | Policy tests and desktop GL/GLES comparisons, including a mid-frame mode change |
| 3 | Button transitions retain screen and world points. The file-static pick is gone. | Pointer latch tests cover a moving ray and a skipped interface update. Unit identity is separate. |
| 4 | Shared file lookup, layer-aware models, media, aliases and cache inputs | Dependency swaps and warm/cold comparisons. The suspected animation leak did not reproduce. |
| 5 | Shared file lists and protocol 14 checks for the scenario script and its includes | Two-process content tests cover quickstart and lobby changes |
| 6 | Mission owns `GameSystem`. Mod and view/input helpers build in isolation. | Three settings migrated and two isolated CMake targets established |

### Implemented, awaiting verification or merge

- [x] **P0, integrated build.** `039b47f64` (#386, #387 and #388 in) passed
  [CI](https://github.com/nicholasthorn/mc2-pi/actions/runs/51144841691) and
  [Smoke](https://github.com/nicholasthorn/mc2-pi/actions/runs/51144841907).
  The save and load step ran on x64 desktop GL, plain and sanitized. The check
  of who is let into a network game ran in the sanitized multiplayer job.
- [x] **P0, phase 3.** [#386](https://github.com/nicholasthorn/mc2-pi/pull/386)
  (world picker and pointer tests) and [#388](https://github.com/nicholasthorn/mc2-pi/pull/388)
  (unit and building picks on frames without a tick) are merged and passed
  together in the runs above. Neither has been tried on a headset. A click that
  keeps its unit is [#389](https://github.com/nicholasthorn/mc2-pi/pull/389), open.
- [x] **P0, phase 1B.** [#387](https://github.com/nicholasthorn/mc2-pi/pull/387)
  is merged. Old and new code settled the same two wins with identical saves,
  pay, 'Mechs and pilots. A 'Mech already in the inventory was compared by
  reading only. The persistence tasks stay open. Saving a win as soon as it is
  counted is [#390](https://github.com/nicholasthorn/mc2-pi/pull/390), merged since.
- [ ] **P1, phases 0, 2 and 4.** Finish the [target matrix](#target-matrix)
  and [hardware checks](HARDWARE-TESTS.md). Include both variant dialogs,
  Quest tracking, HUD and tabletop switching, phone AR, Pi and Quest terrain
  cache load times. Record device, renderer, build and result.

### Remaining work in priority order

| Priority | Next step | Completion evidence |
| --- | --- | --- |
| P1 | [Preserve the selected unit](#p1---preserve-the-selected-unit) | The actual order still targets A after B occupies its previous position |
| P1 | [Check restore fidelity](#p1---check-restore-fidelity) | CI catches unexpected differences and a separate run measures ordinary gameplay without reseeding |
| P2 | [Consolidate ABL discovery](#p2---consolidate-abl-discovery) | Compiler and lobby agree on dependencies, including a mod calling a library |
| P2 | [Continue state migration](#phase-6---enforce-ownership-and-dependencies-incrementally) | One authoritative owner per migrated setting, tested through mission transitions |
| Before persistent contracts | [Persist campaign identity and settlement](#before-persistent-contracts) | Reapplying an outcome pays once. A new attempt on the same map can pay again. |

Linear campaigns and offline media work can continue independently. Keep
the [future directions](#future-directions) separate from refactoring exit
checks. Reproduce suspected defects before changing behavior.

Three documents own subjects this plan touches, and it defers to them:
[REMASTER-ALIGNMENT.md](future-features/REMASTER-ALIGNMENT.md) for file
layout, names and what comes from the Vulkan remaster,
[MOD-FORMAT.md](future-features/MOD-FORMAT.md) for mod layers and what they may
replace, and [SAVE-COMPAT.md](future-features/SAVE-COMPAT.md) for the save
format. Preserve positional records and document optional extensions.

## Order of work

The phase numbers identify dependencies. Use the handoff above to choose
the next task. Mission setup and the first mod fixes are already merged.

| Phase | Outcome | Dependencies |
| --- | --- | --- |
| 0 | Repeatable checks for the behavior being changed | Add each fixture just before its first use |
| 1 | Shared mission setup and safe failure paths | Mission fixtures |
| 1B | Optional shared mission outcomes for branching stories and contracts | Phase 1 and a campaign progression fixture |
| 2 | Separate rendering, input and UI policy | Target matrix |
| 3 | Consistent input across display and game updates | Phase 2 and mission reset points from phase 1 |
| 4 | Predictable mod and cache resolution | Asset fixtures, can start alongside phase 1 |
| 5 | Shared gameplay content discovery | Phase 4 and the rules policy from phase 1 |
| 6 | Explicit ownership and build boundaries | Apply as each earlier boundary settles |

For a new authored campaign, verify mod media on a clean installation.
For branching consequences or repeatable contracts, finish phase 1B first.

Land changes in small, independently testable pull requests. Keep existing
entry points as adapters during migration. Separate file moves, extraction
and intentional fixes so a regression can be traced to one change. Record
landed changes and test results in a log file per branch
([log/](log/README.md)), and tick them off here.

## Phase 0 - Establish regression coverage

- [x] Choose a stock mission and a campaign save that can be exercised
  repeatedly (below). Record the build, data set, rules, seed and relevant switches.
  Keep external game data and generated saves outside the source tree.
- [x] Add small synthetic fixtures to [the unit suite](../tests/unit/CMakeLists.txt)
  for missing and overridden FIT values, layered files and input sequences.
  Reuse the existing mod layer, VR controls and input latch tests.
- [ ] Capture the current target behavior for desktop GL, flat GLES, desktop
  with `MC2_VR_PATHS=1`, Quest headset and tabletop, and phone AR. Record
  view count, culling, pointer routing, text entry and update cadence.
  Mark hardware observations that still need verification. Phase 2 records the
  completed desktop comparisons and the remaining device checks.

**Exit check**. Each change below has a reproducible comparison. A test
for a confirmed bug should fail on the old code and pass with the fix.
Do not freeze accidental behavior into the expected results.

### Phase 0 baseline

Use a disposable stock game directory. The smoke script installs binaries
and shaders into it. Start with minimum preferences, no mods and a fresh
config directory. The following Linux commands assume `build` is configured
and `game` points to that disposable copy.

```sh
cmake --build "$build" --target mc2 mc2res_64 mc2_tests
ctest --test-dir "$build" --output-on-failure
export XDG_CONFIG_HOME="$build/phase0-config-$$"
mkdir "$XDG_CONFIG_HOME" || exit 1
unset MC2_ACTIVE_MOD MC2_MOD_DEPS MC2_VR_PATHS
walk=mainmenu,campaign,mission,pilotreview,missionselection
walk=$walk,mainmenu,save+name,missionselection,mainmenu,load+pick,missionselection
bash scripts/smoke.sh --build-dir "$build" --game-dir "$game" \
  --missions mc2_01 --frames 600 --deterministic --ui "$walk" --log-dir "$build/phase0"
```

The mission runs twice at 30 steps per second with seed 1 and sound off.
Compare the two end states within the same build, and a change's with those
of unmodified `pi-port` run in the same setup: recorded values from another
machine or data set do not match. The separate UI walk wins the first campaign
mission, saves as `uismoke`, reloads it and returns to mission selection. The walk has its own temporary profile.
[campaign-save.fit](../tests/smoke/campaign-save.fit) only seeds the single
mission list. The campaign walk does not cover an in-mission IMS restore:
phase 1 covers that separately with `scripts/smoke.sh --restore`.

| Fixture | What it verifies | Still to test |
| --- | --- | --- |
| [Game system FIT](../tests/unit/test_gamesystem.cpp) | The shared reader applies overrides and defaults of 5 trees and 1280 distance | Compare live start and restore under the same content in phase 1 |
| [Button sequence](../tests/unit/test_input_latch.cpp) | A tap during a drag survives extra display updates and is consumed once | Pair the click with its original world hit in phase 3 |
| [Dependency swap](../tests/unit/test_derived_file.cpp) | Layer precedence and warm shape caches across dependency changes | Exercise mixed model and animation sources in phase 4 |

### Target matrix

These are expected behaviors after phase 2. See phase 2 for observed results. Record actual views, terrain edges, HUD hit behavior, save name
and steps per display frame for the same scene. Check both ordinary and forced desktop runs
before changing any behavior.

| Mode | View and culling | Pointer and save name | Update scheduling |
| --- | --- | --- | --- |
| Desktop GL | Flat, game camera | Mouse, ordinary dialog | Interface per frame, game on the 30 Hz tick |
| Flat GLES on Pi | Flat, game camera | Mouse, ordinary dialog | As above |
| Desktop GL with `MC2_VR_PATHS=1` | Flat, expanded terrain drawing | Mouse, ordinary dialog | As above |
| Quest headset | Two tracked views, expanded terrain | Controller ray, generated name | As above, per headset frame; one with the path worker busy skips both |
| Quest tabletop | Two views, tabletop bounds | Controller and HUD, generated name | As the headset |
| Phone AR | One tracked view, tabletop bounds | Touch and HUD, generated name | As above |

The tick is [SIM-TICK.md](future-features/SIM-TICK.md): each frame runs the
interface once and zero or more fixed 1/30 s game steps, and units are drawn
between the last two steps.

## Phase 1 - Share mission initialization and restoration

**Shared setup landed 2026-12-22.** Results are in the logs of
[the load's outcome](log/2026-12-22-fix-mission-load-outcome.md),
[the shared reader](log/2026-12-22-refactor-shared-game-system.md) and
[the restored mission's look](log/2026-12-22-fix-restored-mission-look.md).
Structural checks and persisted script settings have since landed. Gameplay
equivalence is still under investigation.

Start in [Mission::init](../code/mission.cpp), [Mission::load](../code/saveload.cpp)
and the [Android resume caller](../code/mechcmd2.cpp). Resume currently
starts a mission before loading over it, which can mask missing setup.

- [x] **First change**. Return an explicit outcome from `Mission::load`, so
  its callers can distinguish a restored mission from a failed load.
  Preserve the existing protection against repeatedly trying a bad resume
  file.
- [x] Extract one reader for the shared `gamesys.fit` settings and defaults:
  `readGameSystem` (`code/gamesystem.h`) reads, `loadGameSystem`
  (`code/mission.cpp`) applies, for a new mission and a restored one. Tests
  cover values present, absent and changed between two reads.
- [x] Move the remaining shared configuration and subsystem setup in small
  groups: the sky (`Mission::readSky`), what the last mission leaves behind
  (`Mission::resetPerMission`), valley fog and the ground bake. The rest of
  the two functions creates a world or restores one, and stays apart.
- [x] Trace the first use of rules during startup and restore. **No change
  needed.** The AI rule is the only one used while a save's objects are
  rebuilt, and it is published first. Every other rule is read where it is
  used, during play, by when all are published. What is derived from the
  weapon range rule (a unit's shortest, longest and best range) is in the save.
- [x] Retain the [save format](future-features/SAVE-COMPAT.md). Exercise
  ordinary start, quickstart, in-mission restore and suspend/resume.

### P1 follow-up - Reject an unusable save before destroying the mission

**Done 2026-12-22.** [`checkSave`](../code/savecheck.h) walks the whole save
before anything is torn down, for a manual load and an Android resume alike.
What each kind of damage did before is in the log of
`fix/reject-save-before-teardown`. A changed byte in a packet stored raw
still passes: those have no checksum.

- [x] Extend [the restore smoke test](../scripts/smoke.sh) with disposable
  copies of a valid save. Independently remove the end marker, damage the
  logistics packet and omit a required mission packet. Include a supported
  older save without a brain record as a positive control.
- [x] Check required packet structure, mission identity, readable logistics
  and required content while the running mission is still intact. Distinguish
  missing optional legacy metadata from invalid required data. Reuse the
  same checks for manual load and Android resume.
- [x] Verify rejection leaves the original mission playable. Nothing is
  touched before the checks pass, so there is no input, progress, timer or
  callback state to restore. A refused resume returns to the menu and
  leaves nothing for the next launch to retry.

### P1 follow-up - Compare gameplay after a restore

**Compared 2026-12-22.** `MC2_STATE_LOG` writes the mission's state each tick
([statelog](../code/statelog.h)) and
[restore_compare.py](../scripts/restore_compare.py) compares the ticks after
a save with the same ticks after loading it.
[restore_differences.txt](../scripts/restore_differences.txt) lists each
difference left, with its reason. Smoke runs it since 2026-12-23.

- [x] Run the same data, rules, seed and input for 200 simulation ticks.
  Save at tick 100, reload and advance another 100 ticks. Compare
  immediately after load and at each tick to 200. Use simulation ticks
  rather than displayed frames. Log the first differing field and tick.
- [x] Compare objective status, mission timers, pilot and unit condition,
  AI state, script variables, support availability and published rules.
  Check the tree visibility and extraction distance with default and
  overridden FIT settings: a load keeps both. Exclude transient rendering,
  UI and audio state. Document any intentional differences before making
  this a CI check.
- [x] Save with a script override enabled, change it and reload. Compare
  with loading over a different mission and with a fresh process resuming
  the same save. Cover tutorial invulnerability, `neverEndingStory` and
  salvage, repair, artillery and deployer overrides. From a save without
  the block below, none of the three loads gives the value that was saved:

  | Load | Script settings after it |
  | --- | --- |
  | Over the same mission | what they were just before the load |
  | Over another mission | the defaults |
  | A fresh process resuming | the defaults |

  A script that toggles a support option again after such a load leaves it
  the wrong way round. No stock mission can be saved with one of these set:
  the tutorials cannot be saved, and set invulnerability on every tick.
- [x] **Save compatibility decision.** Decided by the user, 2026-12-22:
  optional named fields. The `[ScriptState]` block in the save's mission data
  ([scriptstate.h](../code/scriptstate.h)) holds what belongs to the mission,
  and all three load paths restore it:

  | Setting | In the save | From a save without the block |
  | --- | --- | --- |
  | Orders a script's state has finished | yes | none finished: given again |
  | Salvage, repair, artillery and deployer overrides | yes | as in the table above |
  | Invulnerability | yes | as in the table above |
  | Script timers | yes | left running as they were |
  | `neverEndingStory`, a cheat key | no: off after each load | off |

  The positional IMS records are unchanged, and older builds ignore the block.

### P1 - Check restore fidelity

The [state logger](../code/statelog.cpp) samples the shared random stream
and reseeds it after every recorded state. This helps isolate other causes
of divergence. It also changes gameplay. Passing this comparison alone
cannot establish that an ordinary saved battle continues identically.

- [x] (2026-12-23: `smoke.sh --play-on`, a step of `smoke.yml` on x64 desktop GL.
  Each run also spoils its own states, one unit moved and one tick gone, and
  fails if the comparison lets either pass.) Add a bounded comparison to CI using [restore_compare.py](../scripts/restore_compare.py)
  and the [known differences](../scripts/restore_differences.txt). Start
  with `mc2_10` and `mc2_16`, 100 ticks each. Fail for missing ticks, new
  fields that differ or exceeded allowances. Retain both logs and report
  the first differing tick and field. Exercise a deliberate mismatch.
- [x] (2026-12-23: it persisted, for two reasons; one is fixed. See
  "What made the battle of `mc2_19` drift" below.) Repeat the scripted `mc2_19` battle after the script-state change.
  An earlier 60-tick comparison saw firing and movement differ from tick
  14 after load. Confirm whether it persists. Compare an uninterrupted
  control, a save without reloading and a restored run with observation
  that neither consumes nor reseeds the game's random stream.
- [x] (Decided by the user, 2026-12-23: not done, a loaded battle keeps
  rolling new random numbers. The draws were traced, see below.)
  Trace simulation and cosmetic draws separately. Isolate simulation
  randomness from effects and UI, then persist its state with a documented
  legacy fallback. Check that changing cosmetic load leaves combat draws
  unchanged and that the next simulation draw matches after a restore.
  Check replay and network behavior before changing seeded sequences.
- [ ] Review exceptions for turrets, gate state, sensor timing and chance.
  Distinguish bounded initialization differences from combat divergence.
  Remove allowances when fixed and justify any remaining unbounded ones.
  Done so far (2026-12-23): a turret's flags must match but for the one that
  says it faces its target; gates may differ 3 ticks (was 4) and contacts 2
  (was 6), the most seen being 3 and 1. Still without a limit: `mission:chance`,
  and an idle turret's rotation, wait and facing, two ticks ahead for good.

**What made the battle of `mc2_19` drift** (2026-12-23, x64 desktop GL). The
runs were watched with `MC2_STATE_LOG_RESEED=0`, which neither draws nor
reseeds. Saving without loading changes nothing: the same 6,745 draws and the
same end state. After a load the battle parted at the 7th tick. Each cause was
then removed in turn, in builds that were not kept:

| Removed | Fields that differ, 90 ticks |
| --- | --- |
| Nothing | 260 |
| Chance only: random numbers set alike at the save and the load, effects on their own | 218, from the 17th tick |
| Weapon mounts only | 280 |
| Mounts, and random numbers set alike, but effects still on the same ones | 264 |
| Mounts, random numbers set alike, effects on their own | 4, and all 516 of the game's draws the same |

Over 300 ticks the last row has 9 fields: one vehicle's route, and contacts a
tick or two apart. All 1,758 game draws are the same, one of them a tick later.

1. **Weapon mounts: fixed.** A mech's save record got the first 10 bytes of its
   mounts' countdowns, not the first 10 mounts, so after a load the third mount
   and those after it could fire at once.
2. **Chance: kept as it is** (the user, 2026-12-23). Three of four draws in this battle are
   for looks: a beam's wiggle, idle turrets, building animations. A load draws
   for looks too, so saving the random state alone does not help (fourth row).
   After a load the odds are the same and the rolls are new.

A vehicle's mounts are not in its record at all. Here that changed nothing: it
fires from another mount, for a quarter of a second at most.
The mech record has room for ten mounts: Omnitech's mech with twelve still
loses the last two.

**Exit check**. Rejected loads leave the battle usable. Valid loads retain
settings, script consequences and gameplay state across launch paths.
Report diagnostic comparisons and ordinary gameplay comparisons separately.

## Phase 1B - Separate mission outcomes from campaign progression

**Started 2026-12-22** at the user's word, before anything needs it. Two fixes since
the review are part of the behaviour to preserve: a reloaded campaign does not
pay an operation's money again (#351), and rewards go through the C-Bill rule
(`LogisticsData::objectivePayout`).

The capture and stock settlement work landed in PR #387. Its first consumer
handles wins. Test the existing loss and retry paths independently. The
remaining tasks apply before persistent contracts or branching outcomes.

[LogisticsData::settleMission](../code/logisticsdata.cpp) (`setMissionCompleted`
until the first change below) advances the current group, pays for successful
objectives and rebuilds the roster, which it did from live movers. [Logistics](../code/logistics.cpp) can destroy the mission
immediately on a campaign finale. On the ordinary results path,
[MissionResults::begin](../code/missionresults.cpp) autosaves the settled
win, salvage and pilot choices follow, and `end` saves over it with them.
Preserve those distinctions.

- [x] ([missionoutcome.h](../code/missionoutcome.h). Read for a win only so far,
  as a loss settles nothing.) **First change**. Capture a plain mission outcome before advancing
  the group or destroying the world. Include the originating mission or
  contract instance, result, objective outcomes and deployed unit outcomes.
  Copy the needed facts while movers exist. Compare against stock rewards
  and roster changes before switching any consumer.
- [x] (`LogisticsData::settleMission`.) Keep [stock group progression](../code/logisticsmissioninfo.cpp) as
  the first consumer. Preserve mandatory missions, hidden unlocks, small
  wins, losses, retries and the finale. Keep single missions and LAN games
  outside campaign settlement.
- [x] Separate automatic consequences from later salvage and promotion
  choices. Identify the accepted attempt so reopening results or resuming
  cannot apply a reward twice. Define what can be saved at each step.
  Outcome (2026-12-22): no attempt ID was built, as no way was found to pay
  a win twice: a mission's end is settled once and every save carries its own
  money. The campaign is saved when a win is settled, and again, over it,
  after the player's choices.
- [ ] (Parked until lasting damage is wanted.) Before adding lasting damage, carry an owned unit's campaign ID
  through deployment, recovery and save/load. Test two identical variants
  with pilots swapped and one destroyed. Inventory reconstruction currently
  allocates instance IDs, so verify continuity before reusing them.

### Before persistent contracts

- [ ] Assign a persistent attempt ID at acceptance or deployment. Carry it
  through save, resume, results and settlement. Validate that the outcome
  belongs to the active campaign and attempt before advancing the group.
- [ ] Persist the outcome ID and applied consequences together. Interrupt
  before and after automatic rewards, salvage and promotion, then reload
  and reopen results. Verify money, progression, roster and pilot gains
  each change once. Repeat the map under a new ID and verify a new payout.
- [ ] Give owned units and pilots stable campaign IDs. Swap pilots between
  identical variants, lose one, recover another and round-trip the save.
  Keep battle watch IDs local to results imagery. Persist facts needed by
  later story events without looking up a destroyed mission object.

**Exit check**. Stock campaign progression, money, pilot status and inventory
match the baseline. Replaying the same outcome cannot duplicate rewards.
A repeat contract on the same map can legitimately pay again. A final
mission and a loss both work without assuming a normal results screen.

## Phase 2 - Separate presentation decisions

### P0 follow-up - Verify the policies independently

The camera snapshot and separate control policy have merged. Remaining
checks concern real-device behavior and the two variant dialogs.

- [x] Test rendering, input and text entry independently. Include flat
  desktop with a controller, forced desktop with a keyboard, phone AR and
  Quest. Group policy by responsibility where it helps. Avoid a shared
  assertion that every rendering flag requires stick panning.
  Done: the picture (`gos_GetPresentation`) and the controls (`gos_GetControls`)
  are separate, and [each value has its own test](../tests/unit/test_presentation.cpp).
  A controller on a desktop is no part of the session, so it plays as flat.
- [x] **Diagnostic controls decision.** Record which of tracked view,
  ground overlays, script-visible VR state and Ctrl+arrow panning the
  forced desktop mode should simulate. Preserve intentional diagnostics.
  Verify ordinary keyboard naming in all three dialogs.
  **Decided by the user, 2026-12-22:** forced mode keeps the first three and
  drops the panning. They are what the diagnostic is for: the picture, and
  scripts that ask `isVR`. Ctrl+arrow turns the light as on any desktop. The
  Quest and the phone's tabletop keep their panning.

  Naming: the save dialog was run (it waits for a name). The two variant
  dialogs ask the same tested value and were not run.
- [ ] Change mode during a cut and between updates. Check that geometry
  reservation and submission use the same camera view, interface cameras
  use their own settings and late head poses still update. Test selection
  against the game camera when the drawn terrain window is wider.
  The change of mode is done: switched between the ground being built and drawn,
  no frame mixes two views (two did before). The rest is only read, not run:
  interface cameras keep their own view, the eyes' poses are still taken as they
  are drawn, and selection asks `Camera::seesForGame`. It needs a headset.
- [ ] Record actual results against the phase 0 matrix, including HUD hit
  testing and tabletop layout after a mode change. Mark hardware still
  unavailable in [HARDWARE-TESTS.md](HARDWARE-TESTS.md).
  **On a PC, 2026-12-22** (llvmpipe, mc2_19, 480 frames, desktop GL and GLES):
  flat, `-stereo` and `MC2_VR_PATHS=1`, with and without a turned head, play and
  look as they did before phase 2. So does the tabletop forced on a desktop, and
  switched on and off in mid-mission. HUD hit testing, the framing over a real
  table and all of Quest, phone AR and the Pi are unavailable here, and listed
  in `HARDWARE-TESTS.md` ("Presentation decisions").

### Merged presentation changes

The former `gos_IsVR` callers now use the policies listed below.

- [x] **First change**. Extract the generated-name decision from
  [logistics dialogs](../code/logisticsdialog.cpp). Test that forcing
  desktop rendering paths leaves ordinary desktop text entry intact.
  The dialogs ask `typingIsSlow`, below.
- [x] Group remaining callers by what they need. Distinguish tracked views,
  tabletop projection, pointer source, UI policy, culling and render cadence.
  Derive the values from the active session and refresh on mode changes.
  `gos_GetPresentation()` ([gos_presentation.h](../GameOS/include/gos_presentation.h))
  works them out from the session each time, so nothing can be out of date.
  What the controls do is apart from the picture, in `gos_GetControls()`;
  `gos_IsVR` is gone.
- [x] Pass a consistent view description through camera, terrain, object
  drawing and texture submission. Preserve the distinction between what a
  headset can draw and what a player can select in [objmgr.cpp](../code/objmgr.cpp).
  The camera takes the view at the start of its update and keeps it until the
  next; everything that builds or draws the frame reads it there (`drawnView`,
  [camera.h](../mclib/camera.h)). A frame's meshes are reserved while the
  objects update and dropped if they are drawn with other flags, so the
  answer must not change in between, as a script's cut could make it. The
  eyes' poses and the camera's place over the table stay with the session:
  they have to match what the headset gives at that moment.
- [x] Replace the shared `vrTableClearRadius` variable with an explicit
  measurement passed from UI layout to camera setup. Invalidate it on
  layout, resolution and mission changes.
  The mission hands the camera a `vr_eye::TableClear`: the radius and the screen
  it was measured on. A new mission's camera has none; another resolution,
  or the interface laid out again, voids it. Each is measured at the end of that
  frame. Buttons that come and go are caught within a second, as before.

### What the callers of `gos_IsVR` needed

Every use at `2f5569fd2`, by what it needs and the value it asks for now. "Forced" is `MC2_VR_PATHS=1` on a desktop.

| Need, value | Callers | Forced should have it |
| --- | --- | --- |
| `gpuMeshes`: shapes transformed when drawn, on the GPU | `vrMeshPath` and `GPUTextureFlags` (`tgl.cpp`); in `txmmgr.cpp` alpha to coverage, the sky's fade, the fading shapes and the compass | Yes, what it is for |
| `interfaceMipmaps`: every texture is minified, the interface's too | the samplers (`gameos_graphics.cpp`) | Yes |
| `wholeWindow`, culling: the whole round window is drawn, whatever the game camera sees | `Camera::drawsAll`, and fog that works where a mission's is black (`Camera::renderWorld`; on the tabletop too, where nothing fades, as before); `Terrain::geometry`, `Terrain::isInWindow`, the quad list (`mapdata.cpp`); `updateDrawnAppearances` (`mission.cpp`); the block and vertex tests in `GameObjectManager::render` and `renderShadows` | Yes |
| `edgeFade`: that window ends in fog, except on the tabletop | `Terrain::geometry`, the scene data in `txmmgr.cpp` | Yes |
| `sky`: drawn, except on the tabletop | `GameCamera::render`, which asked for the tabletop itself | Yes, as flat |
| `wholeWindow`, selection: more is drawn than the game camera sees, so a pick also asks `Camera::seesForGame` | the four searches in `objmgr.cpp` | Yes, it goes with the culling |
| `trackedView`: the player looks from their own eyes | field of view and head (`gos_GetVRFieldOfView`, `gos_GetVRHead`); the sky's centre and no letterbox (`gamecam.cpp`); `isVR` for mission scripts (`ablmc2_roster.cpp`); the ground under a screen point and no search off the window (`camera.cpp`) | Yes today: it is how these are tested on a desktop |
| `groundOverlays`: the drag box lies on the ground | `render`, `updateVRDragOutline`, `drawVRDragBox` (`missiongui.cpp`) | Yes today |
| `Controls::stickPans`: Ctrl with the stick pans | the four `rotateLight` commands (`missiongui.cpp`) | No: a keyboard's Ctrl + arrow turns the light |
| `Controls::typingIsSlow`: a save starts with a name | the save, variant and accept-variant dialogs (`logisticsdialog.cpp`) | No |

These ask something narrower already and need no change: tabletop projection
(`gos_GetVRTabletop`), pointer source (`gos_VRPointerActive`,
`gos_GetVRPointerRay`, `gos_GetVRTouchPoint`), device (`gos_VRHeadset`,
`gos_HasDesktopWindow`) and render cadence (`gos_VRHudDue`, `gos_PathsOnWorker`).

**Exit check**. Run the phase 0 target matrix. Verify the desktop diagnostic
mode exercises the desired geometry paths without changing controls or save
names. Compare tabletop framing, HUD placement, drag selection and terrain
edges on device. Record frame-time changes against the same scene.

## Phase 3 - Make world interaction independent of rendering cadence

The [30 Hz simulation](future-features/SIM-TICK.md) normally runs zero or
more steps inside each interface update. A busy path worker can still skip
the interface on a headset frame. The point mismatch was reproduced and
fixed by PR #375. See the [timing audit](future-features/LOGIC-RENDER-SPLIT.md).

[Mission::render](../code/mission.cpp) writes a world pick that
[missiongui.cpp](../code/missiongui.cpp) reads later. The
[main loop](../GameOS/gameos/gameosmain.cpp) can draw a frame from a new head
pose without running the game.

- [x] **First change**. Capture the existing click, hold, drag and release
  sequences in tests. Include a press and release between steps, a moving
  ray, HUD occlusion and tracking loss.
  What a controller points at and what the mouse makes of it is
  [vr_pointer](../GameOS/gameos/utils/vr_pointer.h), out of `gos_xr`, with
  [each sequence tested](../tests/unit/test_vr_pointer.cpp).
- [x] Press over A, skip an interface update while the path worker is busy,
  move the preview to B and release. Trace the button edge, pick sample,
  interface update and issued order. Repeat with zero, one and several
  game ticks per display frame. Assert one click order to A and none to B.
  Repeat across a mission change and verify the pending click is discarded.
  The button latch test alone cannot distinguish the targets.
  It happened, in two ways. The latch kept a press for the next sample, but its
  position and the world point were the newest ones, so a click made while the
  interface was skipped went to B, or was no order at all. And with nothing
  skipped, the cursor was held still through a click while the order went to the
  live ray. `PointerLatch` ([pointer_latch.h](../GameOS/gameos/utils/pointer_latch.h))
  gives each press and release to one sample with its position and world point,
  and a click hold keeps its point ([tests](../tests/unit/test_pointer_latch.cpp)).
  Game ticks run inside an interface update, so their number changes nothing.
- [x] Extract ray intersection and HUD routing from the mission renderer.
  Give the picker explicit terrain, camera and object queries. Keep the
  latest pointer preview available at display frequency.
  [vr_world_pick](../code/vr_world_pick.h) is given the camera, the map, the
  objects and the interface; what the ray meets first is
  [world_pick](../GameOS/gameos/utils/world_pick.h), unit tested. It still runs once
  a drawn frame, after the world.
- [x] Hand off button edges with their corresponding screen position,
  world hit, target and validity. Preserve held input across steps. Clear
  pending samples on mission exit.
  The target is the unit: found as the frame is drawn, by the interface's own
  rule, and carried with the point (`PointerWorldPoint::unit`). Buildings stand
  still and are looked for as before. A sample needs no identifier:
  [PointerLatch](../GameOS/gameos/utils/pointer_latch.h) gives each to one step,
  in order.
- [ ] Decide what a click held as the headset's own menu opens does. It is let go
  there, so it still counts, as it always has.
- [x] Replace `vrWorldPickPoint` and its file-static state once all callers
  consume the explicit sample. Keep mouse and touch behavior covered.

### P1 - Preserve the selected unit

- [ ] Coordinate with `feat/click-keeps-unit`. Capture a mission-scoped
  target identifier with the button edge. Keep the original ground point
  for terrain orders. Revalidate the target when consuming the order.
- [ ] Click A, move A away, put B under the old cursor and consume the
  press. Assert the issued command targets A once. Cover units and buildings,
  skipped interface updates, frames with no tick and ordinary mouse clicks.
- [ ] Define and test the result when A is destroyed, hidden or removed.
  Never silently retarget B. Verify focus loss and mission changes clear
  pending actions, including a held button. Exercise more than eight queued
  transitions in [PointerLatch](../GameOS/gameos/utils/pointer_latch.h)
  and verify no stuck drag, duplicate order or stale release.

**Exit check**. Replay the same input with one and several display frames
per step. A click produces one order at the intended point. A later preview
cannot move that order. A HUD click, invalid ray or stale pick from the
previous mission cannot issue a world order.

## Phase 4 - Resolve assets and derived files consistently

**Original fixes landed 2026-12-22.** Shape precedence and movie playback
now respect layers. KTX2 textures and glTF models joined the lookups
([MOD-TEXTURES.md](../MOD-TEXTURES.md), [MOD-MODELS.md](../MOD-MODELS.md)), and the campaign list is layered. The
multiplayer maps, insignia and variants still list the game folder only, as
`MOD-FORMAT.md` says.

Extend [mod_layers](../GameOS/gameos/utils/mod_layers.h) and the
[GameOS adapter](../GameOS/gameos/gos_mods.cpp) behind the existing file API.
Preserve the [mod format](future-features/MOD-FORMAT.md), including the
distinction between replacement assets and merged game rules.

- [x] **First change**. A mod's ASE or TGL is used over the other one below it,
  whatever their times; times count only within a layer
  ([derived_file.h](../mclib/derived_file.h)). A TGL made from an ASE is saved
  in the ASE's layer.
- [x] Return the selected layer and physical path from lookup. `findFile`
  ([file.h](../mclib/file.h)) gives both for any spelling, for the film player,
  the shape loader, cooked textures and terrain caches. No case needed the
  archive's name.
- [x] Define whether a higher-layer MC2X alias overrides a lower-layer
  stock name. It does (decided 2026-12-22): `mc2xNameIsHigher`
  ([mc2xart.h](../mclib/mc2xart.h)), for data files and layouts alike, with
  the rule in [MOD-FORMAT.md](future-features/MOD-FORMAT.md). Runs without mods
  are as before.
- [x] Distinguish shipped binaries from generated caches. A shape's binary goes
  beside its source; terrain transitions go in a cache folder named after the
  mods' tiles ([terrain_cache.h](../mclib/terrain_cache.h)). Switching a
  dependency and going back to stock are tested. A converter version is not
  needed yet: neither format has changed since the 2001 code.
- [x] **Independent media fix**. A film goes through the layers, and a `.wav`
  from below the film's mod plays only when the film has no sound of its own
  ([film_source.h](../mclib/film_source.h), [MOD-FORMAT.md](future-features/MOD-FORMAT.md)).
- [x] Share listing and lookup rules where layered discovery is supported:
  the campaign list, the game rules and the terrain caches walk the same layer
  list (`gos_ModLayersOf`). The base-only lists (multiplayer maps, insignia)
  are in [MOD-FORMAT.md](future-features/MOD-FORMAT.md); the maps are phase 5's.

### P2 follow-up - Verify lookup and cache inputs

- [x] Compare `fileExists`, `findFile`, `fileRank` and actual opens on
  case-sensitive and case-insensitive filesystems. Include mixed spelling,
  separators, aliases, archive fallback and explicit disk-only queries.
  The queries previously disagreed on case folding. PR #367 made them
  share [findFile](../mclib/file.cpp) for location, path and rank.
- [x] Warm a terrain cache with an unchanged mod and change a contributing
  stock tile or archive beneath it. Also replace a tile while preserving
  size and modification time. Both cases failed against a clean rebuild.
  PR #373 extended the [cache key](../mclib/terrain_cache.cpp) to cover the game
  folder and each file's change time. Load time on the Quest is still to be
  measured ([hardware tests](HARDWARE-TESTS.md)).
- [x] [Animation conversion](../mclib/msl.cpp) reads model node IDs and
  centres as well as the animation ASE. Test a mod model with stock
  animation, the reverse and two models sharing an animation dependency.
  Compare cold, warm and back-to-stock results, including files written
  into lower layers. If model-dependent output leaks between runs, isolate
  it by both inputs. Include the case where the loader regenerates the
  animation every time because both files are in the same layer.
  Did not reproduce 2026-12-22 (PR 376, a test only): a binary is read only
  from a higher layer than its source.

**Exit check**. Stock, active mod, dependency and changed-dependency runs
select the expected assets with cold and warm caches. Stock runs never
consume mod-generated data. Test both synthetic fixtures and a real mod
installation when available.

## Phase 5 - Share content discovery with multiplayer

Protocol 14 checks the mission script and includes. Network games use
stock rules. See [NETWORKING.md](future-features/NETWORKING.md).

Before this phase, `netHashLogisticsFiles` in [multplyr.cpp](../code/multplyr.cpp) repeated discovery performed
by [LogisticsData](../code/logisticsdata.cpp). The lobby checked several data
files, while the mission also loaded separate ABL scripts.

- [x] **First change** ([logistics_files.h](../code/logistics_files.h), same hash as before). Extract the pilot and mech sheet enumeration used
  by both paths. Preserve file order and existing compatibility results for
  identical installs. Compare the discovered files with what loaders open.
- [x] (In [NETWORKING.md](future-features/NETWORKING.md): of the scripts, only
  the mission's runs on both ends, and the lobby now refuses another one, decided
  2026-12-22. `scripts/net_content_smoke.sh` tests who is let in.) Inventory gameplay inputs, including scenario scripts, brain libraries,
  rule policy and mapped filenames. Determine which run on the host alone
  and which peers must share. Test a script-only override before expanding
  the compatibility check.
- [x] ([netfiles.h](../code/netfiles.h), same hash and protocol as before; the log
  has a `[NETFILE]` line for each file.) Use one ordered list of required inputs for compatibility checks and
  diagnostics. Keep cosmetic differences allowed when they cannot change
  play. Handle protocol changes separately under the
  [networking plan](future-features/NETWORKING.md).

### Merged lobby policy

In the original `mc2_m08` experiment a modified client script ended the
mission locally. The lobby now checks shared scripts before launch.

- [x] **Compatibility decision.** (The user, 2026-12-22: refuse them. The map's
  hash covers the script and its includes, protocol 14. No stock or Omnitech
  multiplayer script calls a library function, so the libraries are left out.)
  Decide whether to reject differing mission
  scripts before play. Account for includes and reachable library functions.
  Distinguish required local availability from identical content. Document
  the behavior if peers are allowed to differ, including the observed exit.
- [x] (`scripts/net_content_smoke.sh`, in `smoke.yml`.) Turn the experiment into a repeatable two-process test. Cover matching
  content, a script-only change, an included-file change, a host-only brain
  change and a cosmetic override. Run quickstart and a lobby map change.
  Verify the chosen outcome and actionable diagnostics on both peers.
  Keep any wire-format change separate from the discovery refactor.

### P2 - Consolidate ABL discovery

- [ ] Share directive handling between [mission_script_files.cpp](../code/mission_script_files.cpp)
  and [ablscan.cpp](../mclib/ablscan.cpp), or collect dependencies from the
  compiler. Compare both file lists for nested includes, relative paths,
  comments, duplicate names and mod overrides.
- [ ] Exercise a mod whose scenario calls a library function. Change only
  the library on one peer. Decide how to include reachable shared code in
  the compatibility check while preserving host-only brain and cosmetic
  allowances. Document any protocol change and test it in both lobby modes.

**Exit check**. Matching peers complete a battle. A difference in a required
input is caught before play. A cosmetic-only change still permits joining.
Cover quickstart and lobby map changes.

## Phase 6 - Enforce ownership and dependencies incrementally

**P2 follow-up.** The file splits and pure helpers are in place. Track
state ownership and build enforcement separately. New file moves follow
[remaster alignment](future-features/REMASTER-ALIGNMENT.md).

- [ ] **First change**. For each extracted module, document its owner,
  inputs, lifetime and reset point. Remove obsolete globals and adapters
  once callers migrate. Start with mission configuration, picks and
  tabletop layout.
- [x] `Mission::gameSystem` owns the [settings](../code/gamesystem.h).
  Tree visibility, extraction distance and forest movement cost read
  directly from it. Their globals are gone.
- [ ] Migrate the remaining values copied by `loadGameSystem` one consumer
  group at a time. Check fresh, restored and consecutive missions with
  changed settings before removing each global.
- [ ] Make mission-owned script state authoritative during play. The
  [save representation](../code/scriptstate.h) currently copies live
  globals and logistics overrides. Keep campaign support entitlements
  separate from temporary mission overrides.
- [ ] Test that ending a mission clears transient picks and overrides while
  preserving campaign state.
- [x] Give a small existing helper such as `mod_layers` a CMake target with
  only its declared includes. Build it independently in CI without game,
  SDL, graphics or headset headers. Confirm an accidental game dependency
  fails the check, then extend the pattern to the next isolated helper.
  Done 2026-12-22 for `mod_layers` and `mod_picker` (`mc2_mod_layers`,
  [the rule](../cmake/mc2_isolated_library.cmake)). The VR, AR and touch
  helpers followed the same day (`mc2_view_input`).
- [ ] Keep SDK headers private to GameOS implementations. Move reusable
  helpers needed above GameOS behind public headers or small shared
  targets. Narrow include paths one target at a time in
  [CMake](../CMakeLists.txt), keeping the game, tools and tests building.
- [ ] Add a focused build or dependency check for each established boundary.
  Start with helpers that should compile without SDL, GL or headset SDKs.
  Avoid requiring a whole-tree cleanup to land an isolated improvement.

**Exit check**. Migrated helpers build and test with only their declared
dependencies. A mission can be started, stopped and started again without
retaining interaction state. New target work has a documented integration
point in [ARCHITECTURE.md](../ARCHITECTURE.md).

## Future directions

### Authored campaigns, generated voices and cutscenes

Use the [mission authoring pipeline](future-features/MISSION-AUTHORING.md)
and [staged art workflow](future-features/ENGINE-STAGED-ART.md) first.
[build_campaign.py](../scripts/build_campaign.py) already writes group
intro, briefing and finale references and can package a campaign as a mod.
[build_media.py](../scripts/build_media.py) builds MPEG movies, mapped
briefings and radio clips with WAV audio. A new voice or image provider
can feed these tools without changing the executable.

- [ ] Package a two-mission campaign with an intro, voiced briefing, radio
  objective and finale. Check that referenced assets exist in the resolved
  stack, including a clean install with no copies in the base folder.
- [ ] Compare playing, skipping, suspending and missing a clip on desktop
  and Quest. Verify the same next screen and campaign state, clean audio
  stop and a readable fallback for essential instructions. Check the
  stock `cinema5` to credits special case in `logistics.cpp` separately.
- [ ] For a branching trial, let a rescue in mission one change the next
  briefing and available job. Save and reload between missions. Reuse
  existing group and script facilities where sufficient. Preserve the five
  [MC2X campaign globals](../code/campaignglobals.h) for compatibility.
  Introduce named, campaign-scoped facts only when the story needs them.

### Zone-based mercenary RPG

Follow the [open-world proposal](future-features/OPEN-WORLD.md) as a
design study. Its original engine inventory predates current mod support,
LAN play and saved campaign globals. Recheck its limits before acting on
them. The first prototype can stay single-player and reuse stock maps.

- [ ] Offer two jobs from a contract board. Start an existing mission
  through phase 1 and return a phase 1B outcome. Use one faction standing
  change to alter the next offer and a voiced response. Allow a failed
  job to return to the board. Keep the existing mech bay and pilot screens.
- [ ] Persist the location, standing, accepted job, offered terms and
  resolved mission identity. Save the actual offer or enough versioned
  inputs to reproduce it after content updates. Test loading before launch,
  during a mission and after settlement. Report missing required content
  without silently substituting another job or overwriting the save.
- [ ] Start with optional, versioned campaign FIT data. Verify the embedded
  logistics save and Android resume path before assuming they preserve it.
  Keep stock saves readable and avoid changes to positional IMS records.
- [ ] Measure mission transition time and memory across repeated visits
  on desktop and Quest. Add travel, repair time, persistent damage or
  generated contracts only after the basic loop is worth repeating.

Seamless exploration is a separate feasibility decision. It would require
investigating terrain residency, pathfinding across regions, persistent
object identity, script lifetime and partial-world saves. Defer that work
until uninterrupted traversal is a firm gameplay requirement.

## Verification during rollout

Use the existing [quality roadmap](QUALITY-ROADMAP.md) and CI matrix.
The commands are in [CLAUDE.md](../CLAUDE.md), and phase 0 has the baseline
run.

Check desktop GL and GLES for graphics changes, and Windows MSVC, Linux
x64 GCC and Clang, and Linux arm64 for platform changes. Run affected
Android builds and record Quest, phone and Pi checks in
[HARDWARE-TESTS.md](HARDWARE-TESTS.md). Keep unverified targets visible
when reporting results. A desktop forced-path run covers rendering code
only and cannot establish tracking accuracy or headset frame pacing.
