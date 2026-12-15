# Mission and campaign authoring: the engine side

Written 2026-11-20 as a study; the tools have since been built (see "Order
of work"). Since 2026-12-01 the campaigns themselves, the authoring process
and its stage-by-stage status live in the private repo
`nicholasthorn/mc2-campaigns` (`PIPELINE.md` there); this document keeps
what the engine loads, the engine gaps, and the design of the tools in
`scripts/`. Written from a read of the stock data
(`mc2srcdata/campaign`, `mc2srcdata/missions`), `code/logisticsmissioninfo.cpp`,
`code/objective.*`, `code/missionbriefingscreen.cpp`, the Omnitech work
(`MOD-COMPAT.md`) and the remaster's editor (`mc2-opengl-remastered/editor`).

## Problem

The port plays stock MC2 and the Omnitech campaigns, but there is no way to
make new content short of the 2001 editor, and no shared knowledge of what
makes an MC2 mission good. The aim is a set of Claude Code skills that take a
BattleTech conflict from canon and turn it into a playable, validated
campaign: research, design, build, check.

BattleTech has a deep body of published setting material, and several
sourcebooks are explicitly about structuring missions and campaigns. Those
supply both the canon (who fought where, with what, when) and the design
patterns (tracks, optional objectives, a warchest economy).

## Scope

In:

- New missions on **existing maps** (24 stock, about 100 Omnitech): new
  `.fit` and `.abl` on an existing `.pak`.
- New campaigns: `campaign.fit`, purchase files, operation screens, text.
- Five skills (below) and a validator script they share.
- Small engine changes only where authoring is blocked (see "Gaps").

Out (for now):

- New terrain. Needs an editor; see "Gaps" item 1 and open questions.
- New unit types, models or textures.
- Recorded voice acting and filmed or rendered movies. Narration and stills
  built by script are in: the media spike (2026-11-29,
  `campaigns/testbed/media/`, findings 14 to 18 in its README) makes an
  intro, a briefing and radio calls from spoken lines and still images with
  ffmpeg, played through the stock hooks (`PreVideo`, `Video`, `PlayBIK`)
  with no engine change. The media skill writes the lines and picks the
  images; a person chooses the voice and image providers.
- Multiplayer missions.

## Affected areas

- **Data**: new files only, in a campaign folder; no stock file changed.
- **Game**: possibly a loose-file override for the campaign name and
  operation screens, and the remaining Omnitech ABL commands (see "Gaps").
- **Tooling**: a validator (`scripts/`, Python, unit tested) and `.claude/skills/`.
- **Renderer, platform, shaders**: untouched.
- **CI**: the validator could run on any campaign folder checked in as a fixture.

## What the engine loads

### A mission

| File | Contents | Authoring |
|---|---|---|
| `<name>.pak` | Terrain, heights, textures, the pathing grid, placed buildings and forests | Editor only. Reused, not made |
| `<name>.fit` | Text (FIT/ini). `[Cameras]`, `[Water]`, `[Terrain]`, `[Warriors]`, `[Parts]`, one `[WarriorN]` (pilot profile, brain) and `[PartN]` (object number, team, commander, position, rotation, `ObjectProfile`, `CSVFile`, `VariantNumber`, squad) per unit, `[Teams]`, `[CommanderNGroup:M]`, `[NavMarkerN]`, `[ForestN]`, `[Artillery]`, `[MissionSettings]`, `[Weather]`, `[TheSky]`, objectives | Generated. Stock `mc2_01.fit` is 2,345 lines of regular blocks |
| `<name>.abl` | Mission brain (ABL): triggers, reinforcements, scripted orders | Written; 36 stock examples |
| `missions/warriors/*.abl` | Unit brains (guard, patrol, attack) | Mostly reused |
| `missions/purchaseNN.fit` | `[Mechs]`, `[Pilots]`, `[Components]` for sale before this mission | Generated |

Note: `[PartN]` positions must be on passable ground of that `.pak`; buildings
come from the `.pak`, and objectives name a building (or a unit) by its exact
position.

### Objectives (declarative, in the mission `.fit`)

Each `[Team0ObjectiveN]` has a title and description, priority (primary or
secondary), `ResourcePoints` reward, a marker, ordering flags
(`PreviousPrimaryObjectiveMustBeComplete`, `AllPrevious...`), hidden and
flag-activated triggers (`HiddenTrigger`, `ActivateOnFlag`,
`ActivateFlagID`), and lists of conditions, actions, failure conditions and
failure actions as sub-blocks.

Conditions (`condition_species_type` in `code/objective.h`): destroy all /
a number / a group / a specific unit / a specific structure; the same with
"capture or destroy" and "dead or fled"; capture unit or structure; guard unit
or structure; move any / all / all surviving units / all surviving mechs to an
area; boolean flag is set; elapsed mission time.

Actions: play a movie, play a WAV, display a text message (literal or string
id), set a boolean flag, make new technology available, remove a structure.

Flags chain objectives: stock `mc2_01` has objective 0 ("reach the airfield")
set flag 0, which reveals the next one. A large share of mission pacing (twists,
staged reveals, timed reinforcement warnings) can therefore be pure data, with
ABL kept for unit orders.

### Text

Every player-facing string can be literal text in the file:
`MissionName`/`MissionNameUseResourceString`, `Blurb`, `Blurb2` (briefing
panes), objective `Title`/`Description` with their `...UseResourceString`
flags, and `DisplayTextMessage` actions. The campaign reads `CampaignName` when
`NameID` is absent (`logisticsmissioninfo.cpp:93-100`). Stock uses string ids
into `mc2res.dll`; new content does not need to. A string may span several
lines of the file and keeps its line breaks (`FitIniFile::readIdString`, fixed
in PR #174, up to 8 KB); objective text has its own handling
(`objective.cpp:271-290`), to confirm on the first test mission.

### A campaign (`campaign/campaign.fit`)

`[Campaign]`: `GroupCount`, starting `CBills`, `NameID` or `CampaignName`,
`FinalVideo`.

`[GroupN]`: `NumberToComplete`, `MissionCount`, `OperationFile` (the
operation map screen, an `art/*.fit` + `.tga` pair), `Video`, `PreVideo`,
`Tune` (music), `ABLScript` (group script, used by the tutorial).

`[GroupNMissionM]`: `FileName`, `Mandatory`, `CompletePrevious`, `Hidden`,
`VideoOverride`, `PurchaseFile` (default `purchase_All`), and switches
`PlayLogistics`, `PlaySalvage`, `PlayPilotPromotion`, `PlayPurchasing`,
`PlaySelection`.

Branching is built in: `NumberToComplete < MissionCount` gives the player a
choice of missions; `Hidden` missions appear once unlocked. Money, surviving
mechs, salvage and pilot experience carry between missions; that carry-over is
the campaign's main source of consequence.

## Gaps

1. **Terrain.** No editor in this tree. The remaster has the original MFC
   editor running on its v0.3 renderer (Windows only, its own changelog in
   `editor/EDITOR_CHANGELOG.md`). Options, cheapest first: reuse maps (this
   study's scope); make `.pak` files with the remaster's editor; port the
   editor or write a terrain generator (a project of its own).
   A building a reused map lacks (a DropShip at a landing zone) is placed
   by a spec's `[[building]]` (`type`, a number or its `object2.pak` name;
   `at`; `facing`; `side`, neutral by default): `build_mission.py` adds it
   to the mission's copy of the map's object list (`scripts/pakfile.py`).
   The map's move data, made by the editor, does not know it, so units
   walk through it: put it beside where they go, or rebuild the move data.
   Not yet: a placed building as an objective's target (objectives name
   the catalogue's buildings), or Omnitech's own building types (numbered
   from 1200 in `movobj.fit`, not in `object2.pak`).
2. **Operation screens.** Each group names an `art/mcl_cm_op*.fit` + `.tga`.
   Reuse stock ones at first; a generated screen needs the layout format
   checked (`/mc2-file-formats`).
3. **Mission text messages from ABL.** Stock ABL has no free-text message
   command. Objective `DisplayTextMessage` actions cover most needs; Omnitech's
   `settextmsg`, already supported here, covers the rest at the cost of the
   campaign not running on stock MC2.
4. **Unit availability.** Every `ObjectProfile`/`CSVFile`/`VariantNumber` and
   warrior `Profile` must exist in the loaded tables (stock, or the combined
   Omnitech table). Canon unit lists must be mapped onto what exists, and the
   gaps reported, not papered over.
5. **Where campaigns live.** Stock reads `campaign/campaign.fit`. A second
   campaign either replaces it (Omnitech's approach: a separate game folder) or
   needs a campaign picker. The planned mercenary mode (`merc.fit` in a
   separate game folder, see the 2026-11-17 `newcampaign-guard` log entry)
   meets the same question. Decide before the first campaign ships.

## The pipeline and its status

In the campaigns repo: `PIPELINE.md` (stages, design guidance, what each
stage has been proved on) and `CLAUDE.md`. The tools each stage uses are
here:

| Stage | Tool here |
|---|---|
| Sources, setting bible | `economy.py` (prices for the bible's unit table) |
| Campaign and mission design | `map_catalogue.py` (`campaigns/maps.json`), `map_survey.py`, `economy.py` |
| Mission build, static checks | `build_mission.py`, `build_campaign.py`, `validate_campaign.py`, `economy.py` |
| Media | `build_media.py`, `campaigns/testbed/media/voice.py` |
| Run checks | `smoke.sh` (with `--autoplay` builds), `trace_mission.py`, `offmap_scan.py` |
| Package | `campaigns/testbed/install.sh` (the testbed), adb |

Engine hooks the tools rely on: `MC2_DUMP_OBJECTS` and `MC2_OFFMAP_REPORT`
(`code/mission.cpp`), `MC2_BENCH_DUMP` with `-deterministic`
(`code/benchdirector.cpp`), `-autoexit`, and the `[OBJECTIVE]` and
`[MISSION]` log lines.

## Approach: five skills and a validator

The skills are in the campaigns repo (`.claude/skills/`); as first planned:

| Skill | Input | Output (in `campaigns/<name>/`) |
|---|---|---|
| `mc2-lore` | A conflict or era | `bible.md`: dates, factions, units per side mapped to available profiles and variants (gaps listed), planets and terrain, key people, citations |
| `mc2-campaign-design` | Bible, scope | `design.md`: arc, mission graph, economy curve, purchase plan; `campaign.fit` |
| `mc2-mission-design` | A graph slot, a map | `missions/<name>.md`: objectives as condition/action/flag tables, forces, triggers, beats, text |
| `mc2-mission-build` | Mission spec | `<name>.fit`, `<name>.abl`, `purchaseNN.fit` |
| `mc2-mission-validate` | Built files | Validator report, then a headless run, then a playtest list |

Underneath them: a **map catalogue** (`campaigns/maps.md` or generated):
every stock and Omnitech map with size, biome, buildings (exact positions and
cells, which is how objectives name them), passable regions and stock start
points (every stock part position is known-passable ground). It is how a "jungle base assault" is
matched to a real `.pak`, and how the builder places units on passable ground.

The validator (`scripts/validate_campaign.py`, unit tested):

- `campaign.fit`: every `FileName`, `PurchaseFile`, `OperationFile` exists;
  counts match blocks; at least `NumberToComplete` reachable missions per group.
- Mission `.fit`: block counts match (`NumParts`, `NumObjectives`,
  `NumConditions`...); every profile, CSV, variant and brain exists (brains
  in `data/missions/warriors/`); part positions inside the map; every
  objective condition's `PositionX`/`PositionY` equals a part's start
  position or a building's position exactly (that is how the engine finds
  them; an unmatched building leaves a null for `Status()`); every flag that
  activates an objective is set somewhere; every line is read as the engine
  reads it (blocks and keys only from the first character, keys with the type
  prefix the code reads them with, no string line starting with `[`;
  comments are harmless); a reused map's textures are
  found: `[ColorMap] ColorMapName` (or else the `.pak`'s name) has a
  `textures/<name>.tga`, `.burnin.tga` or `.burnin.jpg`. Without it the
  terrain draws pink and nothing in the log or any run says so.
- Purchase files: every component of every mech on sale is in the
  component list (else the mech is not offered on stock data).
  `build_mission.py` adds each listed mech's loadout (its first variant's
  components with an icon in `compbas.csv`) to the stock list, so every
  mech in `[purchase] mechs` is sold, Clan mechs too: the stock lists name
  those from mission 18 on but leave them salvage only.
- Text: length limits per field (8 KB for a FIT string, less where the
  reading code's buffer is smaller).
- Then: `scripts/smoke.sh --missions "<name>"` (loads, ABL compiles, runs
  N frames without `STOP`), and an in-game screenshot (`-bench` with
  `MC2_SHOT_FRAME`) that a person or the reviewing agent looks at: front-end
  screenshots alone missed the pink terrain.
- Then an autoplay run: a test brain on the player's units plays the
  objectives, and the run must end `[MISSION] ended: won` with every
  primary objective's `[OBJECTIVE] ... successful` line in order. The
  testbed's `tb_autoplay.abl` is hand-written for one mission; the build
  skill would generate one from the spec's objective list.

Rejected: writing a terrain generator first (largest cost, least certain, and
reused maps are enough to prove the pipeline); a single "make me a campaign"
skill (no review point between research, design and build, and too much
context in one pass).

## Order of work

The order the tools were built in. What each stage has been proved on is
tracked in the campaigns repo's `PIPELINE.md`.

1. **Hand-built test mission.** Done 2026-11-20 (`campaigns/testbed/`, branch
   `mission-testbed`): tb_01 on mc2_01's map, three primaries chained by
   flags, a relief lance released by a trigger, a secondary, literal text, a
   one-group campaign. It loads, an autoplay run wins it, and the campaign
   walks through logistics to launch. Thirteen findings in
   `campaigns/testbed/README.md`; the ones that change the plan are folded
   into the validator above. It also found and fixed a crash at the end of
   every won `-mission` run. Not yet played by a person.
2. **Validator**, test-first against stock missions (all must pass) and broken
   fixtures. Built 2026-11-30 (`scripts/validate_campaign.py`, branch
   `campaign-validator`; 39 tests in `scripts/tests/`): counts, references,
   unit positions, flags, comment lines, map textures (a reused map's pink
   terrain is an error that names the fix), movies and sounds. All 46 stock
   missions and both stock campaigns pass with no errors; `install.sh` runs
   it on what it installs. Not yet: buildings named by objectives (needs the
   map catalogue), unit profiles and variants, purchase components, text
   lengths.
3. **Map catalogue** for stock maps. Built 2026-11-30 (branch `map-catalogue`):
   `scripts/map_catalogue.py` writes `campaigns/maps.md` and `maps.json` from
   each mission file (size, sky, rain, water, color map, part starts with
   team and unit, nav markers, the buildings its objectives name) and an
   engine dump (`MC2_DUMP_OBJECTS=1`, `code/mission.cpp`: every building and
   turret with type, name, team, exact position and map cell, as objectives
   see them). The dump settled the cell convention: an objective's `CellX`
   is the map row, `CellY` the column. Not yet: passable regions beyond the
   known starts, a picture of each map.
4. `mc2-mission-design` + `mc2-mission-build` + `mc2-mission-validate`, proved
   by rebuilding the test mission from a spec. Builder done 2026-11-30
   (`scripts/build_mission.py`, branch `mission-builder`): a TOML spec
   (`campaigns/testbed/tb_01.toml`, `tb_02.toml`) of units at catalogue
   starts, objectives (reach, destroy a building by name near a point,
   destroy a group) with `after` chaining, guard and wave brains from
   templates, a purchase list whose components come from a stock list that
   sells the same mechs, and an autoplay brain. tb_01 built from its spec
   validates, wins under autoplay and looks right in game. tb_02, on mc2_03's
   map, validates and its chain works (depot, released reserve), and a
   fixed-step run wins; free runs do not always, because **a reused map keeps
   its own turrets on their stock teams** (five enemy turrets near tb_02's
   route): mission design must count them, and a spec option to remove or
   neutralise them is the next builder feature. Also found: ABL attack
   orders need a building's real part id (now in the catalogue), a
   known-passable point to walk to first, and "obliterate" for neutral
   buildings. Not yet: `mc2-mission-design` (writing the spec), the
   turret option, more objective kinds (escort, defend, timed).
5. `mc2-lore` + `mc2-campaign-design`, proved by Thorin (2026-11-30 to
   2026-12-01, PR #202): a five-mission campaign from the FedCom Civil War,
   built with `build_campaign.py`, every mission won under autoplay, media
   by `build_media.py`, installed on the Quest 3. The content then moved to
   `nicholasthorn/mc2-campaigns`.

Media (stage 6) was proved early, out of this order, by the media spike
(2026-11-29, PR #195): it decides how much of a campaign is spoken, which the
design skills need to know.

## Verification

- Validator: unit tests; every stock mission and campaign validates clean.
- Generated missions: `smoke.sh` on desktop GL and GLES (the content is
  renderer-agnostic, but smoke on both is cheap); a played run by a person
  (`planning/HARDWARE-TESTS.md`).
- Design quality: a person plays it. Record what worked in the skills.

## Open questions

- Where a second campaign lives (Gaps item 5): settled for now, a built
  campaign is `data/campaign/<id>.fit` and appears in New Campaign next to
  the stock one.
- New terrain later: the remaster's editor on Windows, or a port?
- Gates and walled compounds (Thorin's th05, the storm of Blucher's fort
  on mc2_21). Done: gates and the parent of every gate and turret are in
  the object dump (`[OBJECT] gate`, `[PARENT]` by the parent's map cell)
  and the catalogue (`parent`). On mc2_21 that named the east gate's Gate
  Control and the separate Turret Control powering the gatehouse's seven
  turrets. Solved (2026-12-01): the lance first reached the east gate and
  never went through. `MC2_GATE_TRACE=<frames>` (`code/mission.cpp`)
  prints each gate's side and its control's (`[GATE]`), each powered
  turret's (`[TURRET]`) and the player units' move orders (`[MOVE]`); it
  showed the controls never changed side. The cause was a stock bug: the
  ABL `objectChangeSides` called `GameObject::setTeam`, a no-op no class
  overrides, so it changed nothing for any object (no stock mission calls
  it; only the `orders.abi` helpers). It now calls `setTeamId`. With that,
  `defect` turns both Gate Controls and their gates to the player at
  Blucher's fall (210 s), the east gate opens, and the lance takes the
  headquarters (fixed-step autoplay, won at 280 s).
- A reused map's own turrets: `[mission] neutral = [{building, near}]`
  puts a Turret Control on no side (team -1) when the mission starts; its
  turrets follow it and fire on no one until someone captures it. Use the
  catalogue's `parent` to find the control that powers a group of turrets.
