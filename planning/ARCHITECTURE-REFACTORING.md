# Phased refactoring plan for MC2

Written from a static review of `pi-port` at `8b89aa3b0` (2026-12-14) and
checked again on 2026-12-22 against `cc98934c2`; each phase opens with what
that check found. The checkboxes track implementation. The examples below
identify risks to reproduce, and do not establish that a failure occurred in
play: a suspected bug gets a failing test or run first, and is dropped if it
does not fail. See [ARCHITECTURE.md](../ARCHITECTURE.md) for the ongoing
design principles.

Phases 0 and 1 are under way. Phases 1B and 2 to 6 and "Future directions"
wait for the user's go-ahead.

Three documents own subjects this plan touches, and it defers to them:
[REMASTER-ALIGNMENT.md](future-features/REMASTER-ALIGNMENT.md) for file
layout, names and what comes from the Vulkan remaster,
[MOD-FORMAT.md](future-features/MOD-FORMAT.md) for mod layers and what they may
replace, and [SAVE-COMPAT.md](future-features/SAVE-COMPAT.md) for the save
format, which no phase here changes.

## Order of work

Start with mission load cleanup and a test that compares configuration
between starting and restoring a mission. These changes exercise existing
code without requiring a new renderer, content format or device.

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

**If expanding the campaign**. Bring the media lookup check from phase 4
forward for the next authored campaign. Add the mission outcome work in
phase 1B before persistent branching or a mercenary mode. Neither requires
waiting for the presentation refactor. See [future directions](#future-directions).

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
  Mark hardware observations that still need verification. The table below
  is read from the source; the observations wait for phase 2, which needs them.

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
phase 1 adds that check.

| Fixture | What it verifies | Still to test |
| --- | --- | --- |
| [Game system FIT](../tests/unit/test_file_inifile.cpp) | Read overrides of 2 trees and 640.5 distance, then missing keys, then overrides again | Compare live start and restore defaults of 5 and 1280 in phase 1 |
| [Button sequence](../tests/unit/test_input_latch.cpp) | A tap during a drag survives extra display updates and is consumed once | Pair the click with its original world hit in phase 3 |
| [Dependency swap](../tests/unit/test_mod_layers.cpp) | Changing a dependency changes the selected ASE and falls back to the base TGL when absent | Decide whether the TGL is reusable in phase 4 |

### Target matrix

These are expectations from the source (`cc98934c2`), pending
observation. Record actual views, terrain edges, HUD hit behavior, save name
and steps per display frame for the same scene. Check both ordinary and forced desktop runs
before changing any behavior.

| Mode | View and culling | Pointer and save name | Update scheduling |
| --- | --- | --- | --- |
| Desktop GL | Flat, game camera | Mouse, ordinary dialog | Interface per frame, game on the 30 Hz tick |
| Flat GLES on Pi | Flat, game camera | Mouse, ordinary dialog | As above |
| Desktop GL with `MC2_VR_PATHS=1` | Flat, expanded terrain drawing | Mouse, generated name today | As above |
| Quest headset | Two tracked views, expanded terrain | Controller ray, generated name | As above, per headset frame; one with the path worker busy skips both |
| Quest tabletop | Two views, tabletop bounds | Controller and HUD, generated name | As the headset |
| Phone AR | One tracked view, tabletop bounds | Touch and HUD, generated name | As above |

The tick is [SIM-TICK.md](future-features/SIM-TICK.md): each frame runs the
interface once and zero or more fixed 1/30 s game steps, and units are drawn
between the last two steps.

## Phase 1 - Share mission initialization and restoration

**Checked and done 2026-12-22.** What was found is in the logs of
[the load's outcome](log/2026-12-22-fix-mission-load-outcome.md),
[the shared reader](log/2026-12-22-refactor-shared-game-system.md) and
[the restored mission's look](log/2026-12-22-fix-restored-mission-look.md).
One thing is left open:

- A save does not hold what a mission script switched on: the player's units
  being invulnerable (`setinvulnerable`, tutorials) or the support units a
  script allows or forbids (Omnitech). A load in the same mission keeps the
  values of that moment; a resume or a load over another mission starts with
  the defaults. Holding them needs new optional entries in the save, so it is
  left for a decision.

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

**Exit check**. Given the same content and rules, fresh and restored
missions agree on shared settings regardless of the previous mission.
Verify tree visibility and enemy proximity at extraction. A failed load
leaves the UI usable and the caller does not proceed as if it succeeded.

## Phase 1B - Separate mission outcomes from campaign progression

**Checked 2026-12-22.** Still true, and nothing needs it yet. Two fixes since
the review are part of the behaviour to preserve: a reloaded campaign does not
pay an operation's money again (#351), and rewards go through the C-Bill rule
(`LogisticsData::objectivePayout`).

Take this step when a second progression model or a persistent story
consequence needs it. Linear campaigns using existing group rules can ship
without it.

[LogisticsData::setMissionCompleted](../code/logisticsdata.cpp) advances
the current group, pays for successful objectives and rebuilds the roster
from live movers. [Logistics](../code/logistics.cpp) can destroy the mission
immediately on a campaign finale. On the ordinary results path, salvage
and pilot choices come later, before [MissionResults::end](../code/missionresults.cpp)
autosaves. Preserve those distinctions.

- [ ] **First change**. Capture a plain mission outcome before advancing
  the group or destroying the world. Include the originating mission or
  contract instance, result, objective outcomes and deployed unit outcomes.
  Copy the needed facts while movers exist. Compare against stock rewards
  and roster changes before switching any consumer.
- [ ] Keep [stock group progression](../code/logisticsmissioninfo.cpp) as
  the first consumer. Preserve mandatory missions, hidden unlocks, small
  wins, losses, retries and the finale. Keep single missions and LAN games
  outside campaign settlement.
- [ ] Separate automatic consequences from later salvage and promotion
  choices. Identify the accepted attempt so reopening results or resuming
  cannot apply a reward twice. Define what can be saved at each step.
- [ ] Before adding lasting damage, carry an owned unit's campaign ID
  through deployment, recovery and save/load. Test two identical variants
  with pilots swapped and one destroyed. Inventory reconstruction currently
  allocates instance IDs, so verify continuity before reusing them.

**Exit check**. Stock campaign progression, money, pilot status and inventory
match the baseline. Replaying the same outcome cannot duplicate rewards.
A repeat contract on the same map can legitimately pay again. A final
mission and a loss both work without assuming a normal results screen.

## Phase 2 - Separate presentation decisions

**Checked 2026-12-22.** Still true. `gos_IsVR` has about 40 uses in a dozen
files. The save, variant and accept-variant dialogs all generate a name from
it, so all three need the first change. ImGui screens now take the pointer
through their own overlay ([OPTIONS-AND-PICKER.md](future-features/OPTIONS-AND-PICKER.md)).

`gos_IsVR` combined active OpenXR, active ARCore and forced desktop
render paths. Its callers also made
decisions about scrolling and selection.

- [x] **First change**. Extract the generated-name decision from
  [logistics dialogs](../code/logisticsdialog.cpp). Test that forcing
  desktop rendering paths leaves ordinary desktop text entry intact.
  The dialogs ask `typingIsSlow`, below.
- [x] Group remaining callers by what they need. Distinguish tracked views,
  tabletop projection, pointer source, UI policy, culling and render cadence.
  Derive the values from the active session and refresh on mode changes.
  `gos_GetPresentation()` ([gos_presentation.h](../GameOS/include/gos_presentation.h))
  works them out from the session each time, so nothing can be out of date;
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
- [ ] Replace the shared `vrTableClearRadius` variable with an explicit
  measurement passed from UI layout to camera setup. Invalidate it on
  layout, resolution and mission changes.

### What the callers of `gos_IsVR` needed

Every use at `2f5569fd2`, by what it needs and the value it asks for now. "Forced" is `MC2_VR_PATHS=1` on a desktop.

| Need, value | Callers | Forced should have it |
| --- | --- | --- |
| `gpuMeshes`: shapes transformed when drawn, on the GPU | `vrMeshPath` and `GPUTextureFlags` (`tgl.cpp`); in `txmmgr.cpp` alpha to coverage, the sky's fade, the fading shapes and the compass; mipmaps for the interface too (`gameos_graphics.cpp`) | Yes, what it is for |
| `wholeWindow`, culling: the whole round window is drawn, whatever the game camera sees | `Camera::drawsAll`, and the fog that hides where the window ends (`Camera::renderWorld`); `Terrain::geometry`, `Terrain::isInWindow`, the quad list (`mapdata.cpp`); `updateDrawnAppearances` (`mission.cpp`); the block and vertex tests in `GameObjectManager::render` and `renderShadows` | Yes |
| `edgeFade`: that window ends in fog, except on the tabletop | `Terrain::geometry`, the scene data in `txmmgr.cpp` | Yes |
| `wholeWindow`, selection: more is drawn than the game camera sees, so a pick also asks `Camera::seesForGame` | the four searches in `objmgr.cpp` | Yes, it goes with the culling |
| `trackedView`: the player's head is the camera | field of view and head (`gos_GetVRFieldOfView`, `gos_GetVRHead`); the sky's centre and no letterbox (`gamecam.cpp`); `isVR` for mission scripts (`ablmc2_roster.cpp`); the ground under a screen point and no search off the window (`camera.cpp`) | Yes today: it is how these are tested on a desktop |
| `groundOverlays`: the drag box lies on the ground | `render`, `updateVRDragOutline`, `drawVRDragBox` (`missiongui.cpp`) | Yes today |
| `stickPans`: Ctrl with the stick pans | the four `rotateLight` commands (`missiongui.cpp`) | Yes today, though a keyboard's Ctrl + arrow should turn the light: a decision for the user |
| `typingIsSlow`: a save starts with a name | the save, variant and accept-variant dialogs (`logisticsdialog.cpp`) | No |

These ask something narrower already and need no change: tabletop projection
(`gos_GetVRTabletop`), pointer source (`gos_VRPointerActive`,
`gos_GetVRPointerRay`, `gos_GetVRTouchPoint`), device (`gos_VRHeadset`,
`gos_HasDesktopWindow`) and render cadence (`gos_VRHudDue`, `gos_PathsOnWorker`).

**Exit check**. Run the phase 0 target matrix. Verify the desktop diagnostic
mode exercises the desired geometry paths without changing controls or save
names. Compare tabletop framing, HUD placement, drag selection and terrain
edges on device. Record frame-time changes against the same scene.

## Phase 3 - Make world interaction independent of rendering cadence

**Checked 2026-12-22.** Much of the original reason is gone. The 30 Hz tick
(`SIM-TICK.md`, steps 1 to 4) runs the interface every frame, in VR too, with
the game steps inside, so a click is no longer sampled only on some frames.
What is left: the pick is still made while drawing and read by the next
frame's interface, and a headset frame that finds the path worker busy skips
the interface, so a pick can be newer than the click it is paired with
([LOGIC-RENDER-SPLIT.md](future-features/LOGIC-RENDER-SPLIT.md) has the audit). The
globals (`vrPickPoint`, `vrPickValid`) are still file-static and are not
cleared on a mission change. Reproduce the mismatch first; if it cannot be
made to happen, only the clean-up below is worth doing.

[Mission::render](../code/mission.cpp) writes a world pick that
[missiongui.cpp](../code/missiongui.cpp) reads later. The
[main loop](../GameOS/gameos/gameosmain.cpp) can draw a frame from a new head
pose without running the game.

- [ ] **First change**. Capture the existing click, hold, drag and release
  sequences in tests. Include a press and release between steps, a moving
  ray, HUD occlusion and tracking loss.
- [ ] Extract ray intersection and HUD routing from the mission renderer.
  Give the picker explicit terrain, camera and object queries. Keep the
  latest pointer preview available at display frequency.
- [ ] Hand off button edges with their corresponding screen position,
  world hit, target, validity and sample identifier. Preserve held input
  across steps. Clear pending samples on mission exit and focus loss.
- [ ] Replace `vrWorldPickPoint` and its file-static state once all callers
  consume the explicit sample. Keep mouse and touch behavior covered.

**Exit check**. Replay the same input with one and several display frames
per step. A click produces one order at the intended point. A later preview
cannot move that order. A HUD click, invalid ray or stale pick from the
previous mission cannot issue a world order.

## Phase 4 - Resolve assets and derived files consistently

**Checked 2026-12-22.** Still true: [msl.cpp](../mclib/msl.cpp) compares only
the times of the ASE and TGL it finds, whatever layers they came from, and
[mc2movie.cpp](../code/mc2movie.cpp) opens `./data/movies/<name>.mpg`
itself. Since the review, KTX2 textures and glTF models joined the lookups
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

**Exit check**. Stock, active mod, dependency and changed-dependency runs
select the expected assets with cold and warm caches. Stock runs never
consume mod-generated data. Test both synthetic fixtures and a real mod
installation when available.

## Phase 5 - Share content discovery with multiplayer

**Checked 2026-12-22.** Still true: the lobby's hash covers no ABL script
(what it does cover is in [NETWORKING.md](future-features/NETWORKING.md)). A networked game plays stock rules, so rules need no check today.

[netHashLogisticsFiles](../code/multplyr.cpp) repeats discovery performed
by [LogisticsData](../code/logisticsdata.cpp). The lobby checks several data
files, while the mission also loads separate ABL scripts.

- [ ] **First change**. Extract the pilot and mech sheet enumeration used
  by both paths. Preserve file order and existing compatibility results for
  identical installs. Compare the discovered files with what loaders open.
- [ ] Inventory gameplay inputs, including scenario scripts, brain libraries,
  rule policy and mapped filenames. Determine which run on the host alone
  and which peers must share. Test a script-only override before expanding
  the compatibility check.
- [ ] Use one ordered list of required inputs for compatibility checks and
  diagnostics. Keep cosmetic differences allowed when they cannot change
  play. Handle protocol changes separately under the
  [networking plan](future-features/NETWORKING.md).

**Exit check**. Matching peers complete a battle. A difference in a required
input is caught before play. A cosmetic-only change still permits joining.
Cover quickstart and lobby map changes.

## Phase 6 - Enforce ownership and dependencies incrementally

**Checked 2026-12-22.** The remaster-shaped file splits (`FILE-SPLITS.md`) and
the pure-logic headers have landed, so this phase is about ownership only. New
file moves follow `REMASTER-ALIGNMENT.md`.

- [ ] **First change**. For each extracted module, document its owner,
  inputs, lifetime and reset point. Remove the obsolete globals and
  adapters once callers migrate. Start with mission configuration, picks
  and tabletop layout.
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
