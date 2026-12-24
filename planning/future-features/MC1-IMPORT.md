# Importing MechCommander 1 campaigns

Written 2026-12-23 as a feasibility study. Status (2026-12-24): **route
decided; 41 of the 42 missions are converted for Omnitech, each on its
own map, with MC1's own unit brains and mission scripts, and run headless.
None has been played to its end under its script. One mission (`m1x0202`)
is left out, and the train mission runs without its train.**

What is in this repository is this document and the extractor
(`scripts/mc1_extract.py`, `scripts/mc1_formats.py`, with tests). The
converter is a spike on a local branch and is not here (see "Order of
work"); converted missions hold MC1's content and stay on the user's
machine.

Decided by the user, 2026-12-23:

- **Each mission plays on its own MC1 map**, converted to MC2 terrain
  (route B below). Rebuilding on stock maps (route A) is dropped.
- **The target is the Omnitech mod**, not stock MC2: it has nearly every
  MC1 chassis and vehicle, and maps of both MC1 sizes. Neither Omnitech
  nor converted MC1 content can go in a release, so nothing is lost.

The formats were first read from the source of
[MechCommanderRedux](https://github.com/RevenantBob/MechCommanderRedux)
(a C++ reconstruction of MechCommander Gold that ships no game data), set
against this tree's readers (`mclib/`, `code/mission.cpp`,
`code/objective.cpp`, `code/objmgr.cpp`), then checked against a copy of
MechCommander Gold as MechCommander Redux HD installs it. Redux has no
licence file: it is a reference for the formats here, and no code is copied
from it.

## Problem

MechCommander (1998) and its Gold expansion (1999) have a campaign of 30
missions plus 12 in the expansion (`mechcmdr1.fit`, `xmechcmdr1.fit`).
MC2's engine descends from MC1's, so
much of the data has the same shape. Can those missions be played in this
port, and how much of each survives?

## The short answer

- **MC1 missions cannot be loaded as they are.** The archive format, the
  terrain, the object lists, the objectives and the unit brains all differ.
- **A converter is feasible** for everything that is text or geometry:
  forces, positions, objectives, briefings, sound. The two engines share
  the map grid (128 world units per vertex, 3 by 3 movement cells per tile,
  origin at the map centre, +Y north), so MC1 positions should mean the
  same thing in MC2 without scaling (checked: every campaign map has
  `MetersPerVertex` 128).
- **The map converts by a pipeline that already exists as a spike.** MC1
  draws pre-rendered isometric tiles; MC2 draws a 3D height field under one
  large colour map, so the art itself does not come over. But the hex map
  spike (branch `spike/hex-movedata`, `scripts/spike_hexmap/`, local only)
  already turns MegaMek boards into playable MC2 maps: heights, a painted
  colour map, trees, building clusters, a minimap, and movement data rebuilt
  headless by the engine. An MC1 map is an easier input than a hex board: it
  is already a vertex grid at MC2's scale with a height per vertex.

## Rules for the content

- MC1 data is copyrighted. Nothing from it, and no text copied from it, goes
  in this repository, in CI or in a release. The tools read a copy the user
  supplies, as `scripts/mc2x_import.py` does for MC2X.
- **Free is not the same as ours to pass on** (checked 2026-12-24).
  MechCommander Gold is widely described as freeware since 2006: PC Gamer's
  "Reinstall: MechCommander" says Microsoft released the original for free,
  ModDB's pages say "freeware since 2006", and the download sites carry the
  Gold ISO. Redux HD's own README says its download "includes MechCommander
  Gold's files free of charge, with permission", next to "(c) 1999 Microsoft
  Corporation. All rights reserved". What was not found: a statement or
  licence text from Microsoft for the first game. The 2006 Shared Source
  licence that this engine comes from covers MechCommander 2 only. So the
  game is free to get, which is why the tools can ask every player to bring
  a copy; nothing found gives anyone the right to pass on changed copies of
  its maps, text, voices, films or music, and the rule above stands. Whether
  converted missions could ship in a release is the user's decision, and
  would want the terms of the 2006 release, or of Redux HD's permission, in
  writing first.
- The Redux and Redux HD code has no licence (their `licences.txt` covers
  only the open-source libraries they use), and the HD pack is "free and for
  non-commercial use only: it may not be sold". The HD textures, sounds and
  films are therefore local only as well, and never in a release.
- Converted missions stay on the user's machine, or in the private
  `nicholasthorn/mc2-campaigns` if the user says so.
- Fix data, not the engine: no engine fallback for converted data. An engine
  change is on the table only where MC2 lacks something outright (see
  "ABL").

## Per data type

Verdicts: **direct** (a reader or a rename), **lossy** (converts, something
is lost), **re-author** (the tool gives the facts, a person or a skill makes
the MC2 version), **none** (no equivalent).

| MC1 data | MC1 form (source) | MC2 form | Verdict |
|---|---|---|---|
| Archives `*.fst` | count, then 262-byte entries (offset, stored size, real size, name); no version word, no hash | version word, count, 266-byte entries with a hash (`mclib/ffile.h`) | **direct**, with a small Python reader; the game never opens an MC1 FST |
| Packet files `.pak` | `0xFEEDFACE`, seek table, type in the top 3 bits; raw and LZ packets | the same container (`mclib/packet.cpp`), plus zlib | **direct**; `scripts/pakfile.py` needs LZ decompression added (same LZW codec as `mclib/lzdecomp.cpp`) |
| FIT text | same syntax | same | **direct** |
| Mission `.fit`: `[PartN]`, `[WarriorN]`, groups | `ObjectNumber`, `ControlType`, `ObjectProfile`, `Pilot`, `PositionX/Y`, `Rotation`, `TeamId`, `CommanderId`; `[Commander<c>Group:<g>]` lists each group's parts, and a script knows a unit as 512 + c * 384 + g * 12 + its place | the same core keys, plus `CSVFile`, `VariantNumber`, colours, `squadNum` | **lossy**: positions and sides carry over; each unit and pilot is mapped to one MC2 has |
| Mechs, vehicles, weapons | `profiles\*.fit`, component ids into `compbas.csv` | `.csv` per chassis with variants | **lossy**: a table by name. Stock MC2 lacks many MC1 chassis and has no Elementals; Omnitech has all but five kinds (see "Survey"). Weapon variants are not carried: each unit is its chassis' first variant |
| Pilots | `warriors\*.fit` skills and traits | `warriors\*.fit` | **lossy**: skills map; MC1's pilots are not in MC2's string table, so they get stock pilots or new entries |
| Objectives | `[ObjectiveN]` holds only name, type, timer, points, radius; the logic is in the mission's ABL script | `[Team0ObjectiveN]` with typed conditions and actions (`code/objective.cpp`) | **lossy**: the editor-generated script has one block per objective, built from a small set of conditions that map to `build_mission.py` kinds; 74 of the campaign's 112 objectives read in full (see "Survey"). Hand-written conditions are reported, not guessed |
| Mission script `.abl` | same language, plain modules | same language plus `fsm` | **lossy**: of 195 MC1 built-ins, 144 exist in MC2 by name (parameters not yet compared), 51 do not |
| Unit brains (`warriors\*.abl`) | modules driven by mode, action and phase calls | MC2 brains (`corebrain`, FSMs) | **re-author**: most of the 51 missing built-ins are brain calls. Use `build_mission.py`'s brains (guard, wave, convoy) |
| Elevation | `terrain\<map>.elv`: per vertex, one byte, times `MetersPerElevLevel` (22 in the editor's template) | per vertex float in the mission `.pak` packet 0 | **direct** in principle: MC1's coarse steps give terraced ground, to be smoothed |
| Ground look | tile id and overlay id per quad, into pre-drawn isometric tile art | terrain type per vertex, a colour map texture, optional splat materials | **none** for the art. A new colour map is painted from the tile and overlay classes (grass, dirt, concrete, road, water), as `hexmap2.py` paints one from hex terrain, with ground detail on top |
| Roads, bridges, walls, forests | overlay ids, and `.bdg` records (bridge, forest, wall kinds) | overlays in vertex data, bridge and wall objects, tree objects | **lossy**: a table per id |
| Buildings, trees, turrets, gates | `terrain\<map>.obj`: 11-byte records (type, pixel offsets, vertex, block, damage), no rotation | 40-byte records (type, x, y, rotation, damage, team, parent) | **lossy**: positions convert (pixel offsets to world units by a known formula); each MC1 type is mapped to an MC2 building of the same role. Appearance differs |
| Passability, line of sight | `.dat` per-tile cell bits; `.gmm` path graph | per-cell `MapCell` and the global map, in the mission `.pak` from packet 4 on | **rebuild**: derived data. The hex map spike's engine mode does it (`MC2_REBUILD_MOVE`, in `code/mission.cpp` on `spike/hex-movedata`, marked not for merging), from slope, overlays and object footprints as the 2001 editor did. It is not on `pi-port` |
| Map size | blocks of 20 vertices, any count | side of 60, 80, 100 or 120 vertices expected (`mclib/terrain.cpp`) | **direct**: 26 campaign missions are on 120-vertex maps and 16 on 180-vertex ones; Omnitech has maps of both sizes to write into (`a_0_5`, `mw2_8_1`) |
| Campaign order | linear list of scenarios in a campaign `.fit`, operations, movies | groups with `MissionCount`, `NumberToComplete` | **direct**: a linear campaign is the simple case of `build_campaign.py` |
| Purchasing, salvage | master file plus one purchase file per mission | purchase file per group | **lossy**: lists convert through the unit mapping |
| Briefing text | a text file per mission | `Blurb2` and objective text | **direct** (local only: it is their text) |
| Briefing and radio voice | RIFF WAVE packets in sound paks, `radio.csv` | wav, played by the stock hooks | **direct**: extract and wire in, as the Desert Fox voices were. This is the part playtests valued most |
| Pilot videos, cutscenes | Smacker `.smk` | this port's movie path | **lossy**: transcode with ffmpeg; 1998 resolution |
| Music | streamed wav | wav | **direct** |
| Tactical map image | `.tga` per map | generated from the colour map | **rebuild** |
| MC1 rules | sensors, jump jets, artillery, mines as MC1 has them | MC2's rules | **none**: converted missions play by MC2's rules, and balance shifts |

## Routes

Route B was chosen (see the top). A and C are kept for the record.

### A. Rebuild each mission on a stock MC2 map

A tool reads the MC1 mission and writes a **mission extract**: forces by
side with positions, the objectives classified, the briefing, drop weight,
the sound it uses. A person or the campaign skills then pick a catalogue map
(`campaigns/maps.md`) that fits, place the forces on its starts, and write a
`build_mission.py` spec.

- For: uses only tools that exist and are tested; no terrain or move-data
  work; a mission is playable the day it is written.
- Against: it is a retelling. MC1's layouts are lost, and 24 stock maps for
  about 42 missions means repeats. The playtest rule that a map must fit its
  briefing is the binding limit: a mission about a river crossing needs a
  map with a river crossing.

### B. Convert the MC1 maps to MC2 terrain, with the hex map pipeline

`scripts/spike_hexmap/hexmap2.py` (on `spike/hex-movedata`) builds an MC2
map from a grid of terrain: it takes a template mission `.pak`, writes new
heights and normals, plants trees, places buildings, paints the colour map
and the minimap, and the spike engine then rebuilds movement data and
lighting (`MC2_REBUILD_MOVE`, `MC2_RESAVE_TERRAIN`). Eight Strikers
missions and Fist and Dragon were built that way and are won headless.

For MC1 the front end changes and the back end stays:

| Step | Hex boards (done) | MC1 map (to do) |
|---|---|---|
| Read the source | board files, stitched | `.elv`, `.obj`, `.bdg` packet files out of the FST |
| Heights | hex levels, warped and smoothed to hide the hexes | a byte per vertex at MC2's own grid: scale, then smooth the terraces. No resampling |
| Ground classes | hex terrain (woods, rough, road, water) | a table from MC1 tile and overlay ids to the same classes |
| Colour map, detail, minimap | `colour_map`, `detail_texture` | reused |
| Trees | planted by noise in woods | MC1's own tree records, at their own places |
| Buildings | Omnitech clusters stamped where they fit | MC1's own records, each type mapped to an MC2 building of the same role, at its own place |
| Roads, bridges, walls, gates | roads as a painted field | a table per overlay and `.bdg` kind; bridges, walls and gates are objects with move-data meaning, the part most likely to need care |
| Movement data | engine rebuild | reused |
| Forces | from the MegaMek scenario, by rating | from the mission `.fit`, at their own positions |

- For: the missions are the MC1 missions on their own ground, so the map
  fits the briefing by construction. Positions in the mission and its
  script stay valid. Most of the pipeline has been run end to end.
- Against: the spike is not merged and its engine change is marked not for
  merging, so this route first needs that mode in a form `pi-port` accepts
  (a decision for the user). The building table is the bulk of the manual
  work (the editor's table lists 745 object types; the first map uses 80).
  The ground will look like the generated Strikers maps, not like
  hand-painted stock maps.

### C. B on the first mission, A as the fallback (the first recommendation)

Revised 2026-12-23 once the hex map spike was pointed out: with terrain
and movement data already solved there, B is the main route and A is what
a mission falls back to when its map will not convert well.

1. Build the extractor (needed by both routes).
2. Convert the first mission's map with the spike's back end, place its
   forces from the `.fit`, and run it headless.
3. Look at it in the engine and the headset; decide whether the look is
   good enough for the rest.

## Effort

Rough, in working days of agent sessions with the user reviewing, as
estimated before any data was read. Spent so far: about one session for
the readers, the extract, the survey and the first mission twice. The
pieces that remain large are unit behaviour, walls and gates, the 26
unread objective conditions, and briefing and voice.

| Piece | Days |
|---|---|
| MC1 FST and LZ readers, mission extract, tests | 2 to 3 |
| Unit, pilot and weapon mapping table | 1 to 2 |
| Objective classifier from generated ABL | 2 to 3 |
| MC1 front end for the hex map back end (heights, classes, trees) | 2 to 3 |
| Building, overlay, wall and bridge tables | 3 to 5 |
| First mission, converted map, built and smoke-run | 1 to 2 |
| Each further mission (tables grow, objectives checked, voices wired, smoke) | 0.5 to 1 |
| Move-data rebuild made mergeable (if the user wants it on `pi-port`) | 2 to 4 |
| **Route B, whole campaign (about 42 missions)** | **30 to 45** |
| Route A, each mission (map choice, spec, voices, smoke) | 0.5 to 1 |
| **Route A, whole campaign** | **25 to 40**, as a retelling on stock maps |

Not in any figure: playtesting for balance under MC2's rules, and time in
the headset.

## ABL

MC1-only built-ins fall into three sets:

- Six that are present but commented out in `code/ablmc2.cpp` (objective
  timers, strikes, `selectunit`).
- About 35 brain and order calls (modes, guard points, scans,
  `orderpatrolpath`). Not needed if MC2 brains drive the units.
- About 10 others (`playsmacker`, `playwavefile`, `settrainspeed`,
  `setcaptureable`, module handles).

The plan is to translate mission scripts into `build_mission.py` kinds, not
to run MC1 scripts, so no engine change is proposed. If a mission's logic
cannot be expressed that way, the built-in it needs is listed for a
decision.

## Checked against the data (2026-12-23)

With `scripts/mc1_extract.py` on the installed game:

- **Archives.** The FST layout and the LZ are as read from source: the game
  folder's 68 archives open and all 5947 files in them unpack to their
  stated sizes. `MISSION.FST` holds missions, scripts and briefings;
  `TERRAIN.FST` the maps; `ART.FST` the interface art.
- **Scale.** All 42 campaign maps: 20 vertices a block, 128 units a vertex,
  22 units an elevation level. Levels on the first map run 1 to 13.
- **Map size.** 27 maps are 120 vertices a side, which is a stock MC2 map
  (`mc2_11`); 14 are 180, which is Omnitech's larger template; one
  (`m0506`, not in the campaign list as played) is 240.
- **The playable area is a diamond.** MC1's screen looks along the map's
  diagonal, and `.dat` marks the four corners of the square impassable. A
  converted map has ground there that MC1 never let a unit reach.
- **Ground and overlay classes need no table of ours.** The mission
  editor's `teditor\Tiles.csv`, in the game folder, names every tile and
  overlay id: grass, dirt, rough, mountain, cliff, concrete, water, and
  forest, road (paved, dirt), wall, bridge, runway, railroad. On the first
  map MC1's own passability agrees with them: water, cliff and forest
  closed, roads and dirt open.
- **Object names likewise.** `teditor\TedIds.csv` names 745 object types
  with a category. Many MC2 buildings descend from them under the same
  name (Quonset, Geodesic Dome, Grain Storage, Valve Station, Transformer
  Station, Waste Processor, Processing Plant).
- **Object positions.** The vertex-and-pixel-offset placement, done as the
  game does it, puts the buildings the first mission's script names by
  block and vertex where its objectives are, and 42 of 56 roadblocks on
  or beside a road tile (the other 14 ring a salvage stack and two camps).
- **Objectives.** The mission script is machine-written by the editor: one
  block per objective, naming map objects with
  `getTerrainObjectPartId(block, vertex)` and testing `isDead`. A pattern
  match recovers the targets.
- **Forest** is ground art with no objects under it (the first map has
  1028 single trees and 856 forest tiles); a converter plants it.

## Survey of the whole campaign (2026-12-23)

All 42 missions extracted and counted, against the Omnitech converter's
tables (`survey.py` on the spike branch).

- **Units.** 1672 placed units of 111 kinds. Omnitech's missions place 179
  unit kinds, and all but these have one of the same name: Stiletto
  (FRF, as a Jenner), Pilum (as a heavy LRM carrier), Swiftwind (as a
  Hummer), Salvage Rig and Refit Truck (as repair trucks): 45 units on
  stand-ins. The 24 train engines and cars have none and are left out.
  Clan designs go by Omnitech's file names; names checked on Sarna
  (Masakari is the Warhawk; MC1's BSW is the Bushwacker, BZK the
  Hollander, FRF the Stiletto).
- **Objects.** 14884 placed objects other than trees and the 910 street
  lamps (left out), of 206 kinds. 8466
  have an Omnitech building, turret or rock of the same role. 111 are left
  out on purpose (92 gates, markers). 6307 have no entry: mostly props
  with no part in play (1132 debris, 1068 barrels, 649 roadblocks, about
  1400 craters and vents, flags, billboards), but also **684 minefields**,
  136 blast deflectors, and about 1000 objects of 32 types the editor's
  table does not name.
- **Not objects at all in MC1:** walls (5431 tiles of six kinds), bridges
  (379 tiles) and railroad (547) are ground overlays. Omnitech has wall,
  gate and bridge objects; the converter does not place them yet.
- **Objectives.** 112 in all. Their scripts use 43 forms of condition.
  The reader turns these into `build_mission.py` kinds: destroy a named
  building (56 conditions), capture one (24), destroy or drive off a group
  (35), reach an area (15), destroy every enemy (5), capture units (3).
  74 objectives read in full, in 20 missions every one; 7 missions have
  none read and would get a stand-in ("destroy all enemy forces"). The 26
  unread conditions are hand-written flags (an escorted unit arriving, a
  count of captured buildings, a timer the mission script runs itself).
- **Groups.** No mission has more than 16 enemy groups, the engine's
  limit, so MC1's own groups carry over one for one.
- **Allied units** (escorts, prisoners' transports) have no side in
  `build_mission.py`: they are given to the player for now.

## Prototype: the first mission (2026-12-23)

`mis0101`, on its own map, as mission `m1_01` in a stock MC2 game folder.
The converter is a spike on the local branch `spike/mc1-map`
(`scripts/spike_mc1/`), built on `spike/hex-movedata`.

What was run:

- `scripts/smoke.sh` on desktop GL (x64, Mesa llvmpipe, a `pi-port` engine
  build): `m1_01` passes at 3000 gameplay frames, no errors.
- A 9000-frame run with `build_mission.py --autoplay`: the lance destroys
  every objective building and the mission ends **won** at 263 seconds of
  game time, no errors.
- Not run: GLES, a window, the headset. Nobody has looked at it but
  through four headless screenshots.

What came over:

- **The map**, 120 vertices, written into a copy of `mc2_11`'s `.pak`:
  MC1's heights (30 units a level, terraces smoothed), its lake as MC2
  water, a colour map painted from its ground and overlay classes, a
  minimap.
- **Trees**: MC1's 1028 single trees where they stand, and two planted per
  forest tile (2753 in all).
- **Buildings**: 82, of 36 MC1 kinds, each as the stock MC2 building of
  the same or nearest role, where MC1 has them.
- **Movement data**, rebuilt by the hex map spike's engine from the new
  ground, trees and buildings.
- **Forces**: the 17 Clan units at MC1's own positions and facings, three
  player 'Mechs at MC1's drop zone.
- **Objectives**: MC1's three, as the six buildings its script tests,
  each a `destroy_building` with a marker.

What did not, in this spike:

- **MC1's unit behaviour.** Every enemy holds its ground (`guard`). MC1's
  patrols, the trucks that drive off, the alarm that calls the camp out
  and the vehicles its script wakes later are not carried over; the
  vehicles that start asleep in MC1 are awake here.
- **The guard of the third objective** (a unit the script tests by a
  variable, which the pattern match did not follow).
- **Chassis.** Flea stands in for the Commando and Wolfhound for the
  Firestarter; the player's lance is fixed, with no purchase screen.
- **Turrets** (5 laser turrets), **walls** (20 tiles), **the bridge**, and
  props (56 roadblocks, barrels, billboards, 42 objects the editor's table
  does not name).
- **Building facings** (all face one way) and placed-destroyed objects.
- **Cliffs** (passable here) and **the corners** outside MC1's diamond
  (open ground here).
- **The look**: flat colour per ground class, no ground detail yet (the
  hex map spike's detail pass was not used).
- **Briefing text, voice, pilot video, music**: not wired in.
- **Balance**: untested by a person.

Two problems met on the way, both in the conversion, not the engine: a
stock building type with no art in the stock data (not every type in
`object2.pak` can be placed), and the template map's own tarmac and baked
shadows showing through until its per-vertex texture fields were reset.

## Second pass: the first mission for Omnitech (2026-12-23)

`mc1_omni.py` and `mc1_obuild.sh` on the spike branch. `mis0101` as
`m1_0101`, in a one-mission campaign `mc1gold` ("MechCommander").

- Built into an Omnitech game folder with `build_mission.py`:
  `validate_campaign` reports 0 errors. The spike engine loaded it and
  rebuilt its movement data. Smoke-run later the same day (see below).
- On the Quest in the stock app's Omnitech mod folder (mission, textures,
  campaign file; no engine or APK change).
- New against the first pass: the real chassis (Firestarter, Commandos,
  Ullers), 5 turrets, MC1's own nine groups, all three objectives read by
  the general reader.
- `build_campaign.py` reports the default operation screen
  (`MCL_CM_op1_1`) missing from Omnitech's loose art. An earlier campaign
  on the headset uses the same one and plays, so it was left.
- Still missing: everything under "What did not" above except chassis and
  turrets.

### After the first try on the headset (2026-12-23)

The user found no lance and no pilots, and asked for the briefing text, the
voice and the music.

- **Lance and pilots.** An MC2 campaign starts with an empty hangar: the
  mission's purchase file is the only source of 'Mechs and pilots, and the
  converter wrote it empty. It now sells the starting chassis (Commando,
  Firestarter) and offers MC1's first pilots. MC1 itself hands the first
  lance over and skips its logistics screens, and the user chose the
  same: the campaign's first mission has `PlayLogistics = FALSE`, so the
  mission's own three units and pilots drop, and the survivors are the
  hangar afterwards. MC2 then shows no briefing screen for that mission;
  the operation film plays full screen before it instead. MC1 does this
  at the first mission of each operation.
- **Pilots and their voices.** Omnitech already has MC1's pilots (Beast,
  Hawk, Siren and 26 more of the 30, with portraits and voices), so the
  converter names those. Only Skater is missing.
- **Briefing text.** The mission's briefing file, its layout codes
  stripped (`mc1_extract.py` now gives it), as the mission's briefing.
- **Briefing voice.** MC1 has none per mission. What it has is a short
  voiced film per operation (`OPVID1..5`, 176 by 64), which fits MC2's
  mission selection pane: converted to MPEG-1 and named as the group's
  video.
- **Music.** MC1's tune table has MC2's layout (start tunes, win, lose,
  combat loops, logistics). Its 39 tunes are added to Omnitech's
  `sound.snd` as tunes 34 and up, so Omnitech's own stay. The logistics
  tune is the campaign group's; the mission tune is started by a line
  added to the mission script, because `build_mission.py`'s script plays
  none.
- Checked headless on desktop GL with the `pi-port` engine on Omnitech
  data: `smoke.sh` on the mission (1500 frames), and the campaign walked
  from the main menu through mission selection, purchase, the 'Mech bay
  and pilots to the launch. After the change above, walked again: main
  menu, new campaign, the film, straight into the mission. Sound was off there: the music and the film's
  voice are unheard until the headset run.

### Unit behaviour: MC1's own brains run (2026-12-23)

The plan was to read each unit's orders and approximate them with
`build_mission.py`'s guard, wave and convoy brains. It is not needed:
**MC1's brain scripts run in this engine as written.**

- Omnitech still ships MC1's orders library (`orders.abx`, with `Attack`,
  `MovePath`, `Patrol`, `Sentry`, `SetEngageRadius` and the rest); its own
  player brain uses it. The engine also kept MC1's id scheme: a unit is
  512 + commander * 384 + group * 12 + place, `CLAN_STAR0` is 165.
- So a brain needs only what it reaches outside itself:
  - the mission's shared variables (`eternal`: `Flag1..10`,
    `GeneralAlarm`, `gametime`, named buildings), declared in the mission
    script, the buildings set at its start and the clock each frame;
  - building ids: `getTerrainObjectPartID(block, vertex)` in MC1,
    `(row, col)` of the building's cell here, rewritten from the
    converter's own table;
  - unit ids: the converter writes the enemy units in MC1's order, so
    every one keeps its MC1 id (17 of 17 in mission 1).
- Survey of the 370 brains the campaign's 1192 enemy units use: all are
  written by MC1's editor, one block per order, each with a condition.
  Conditions: always (1166), a flag (673), an earlier order done (587),
  been hit (490), the alarm (163), the player in an area (about 130), a
  time (65), losses in a group (about 200), a building damaged or
  captured (about 150). Orders: attack (1042), move (about 400), patrol
  (125), sentry (141), power down or up (134), withdraw (46), attack a
  building (about 100), escort, guard, call a strike (10).
- Mission 1, checked headless on desktop GL (`pi-port` engine, Omnitech
  data): all nine brains compile and run 3000 frames clean. With the
  player started beside them, the three armoured cars of one group
  closed and fought (all three destroyed); the car whose brain waits for
  the player in an area drove off along its path; the fuel truck moved;
  the five parked vehicles stayed powered down, as their brain orders.
- Not carried: what the mission script itself does to those variables
  (its own flag and alarm logic, reveals, strikes), and ids of anything
  that was not converted (their id is 0, and the tool reports them).
  Allied units are still the player's, so `ALLIED_FORCE` is empty.
- This is MC1's script text in the game folder: local and on the user's
  headset only, like the briefing text.
- Tools on the spike branch: `mc1_brains.py`, `brain_survey.py`.

### Walls, passability, ground detail, facings (2026-12-23)

Done in the converter for mission 1, checked headless:

- **Walls.** One Omnitech wall piece a wall tile (`hwall` and `wall` as
  the medium wall, type 204; `lwall` as the light wall, 206), turned along
  the run its neighbours show, two pieces at a corner. The move-data
  rebuild numbers them as walls (26 on mission 1), so they block and can
  be shot down.
- **Gates.** MC1's gate objects (92 in the campaign) become the gate of
  the wall they stand in (205 or 207), linked to the nearest converted
  Gate Control by its cell. Mission 1 has none, so this is written but
  not run.
- **Bridges.** Omnitech has no bridge to place, so a bridge tile is a
  causeway: its four vertices are kept above the water. Mission 1 has one
  tile. 379 bridge tiles in the campaign; long bridges will want a look.
- **Cliffs, forests, the corners.** MC1's own passability is used, not
  slope: `.dat` gives nine bits a tile, one a move cell, in row order
  (neighbouring tiles agree on that order, not on the other). The
  converter writes a byte a move cell (`ID.block`) and the spike engine's
  rebuild closes those cells (`MC2_REBUILD_BLOCK`, a build-time option of
  the spike, not a runtime fallback: the result is ordinary move data in
  the `.pak`). So cliffs, forest tiles, water, MC1's props and the
  corners outside the diamond are closed exactly as in MC1; wall and gate
  tiles are left to their objects. Mission 1: 74% of cells closed (the
  corners are half the map). The corners are dimmed on the colour map.
- **Ground detail.** The fine texture of Omnitech's `Random_Maps`
  ground textures, by ground class (the hex map spike's
  `detail_texture`), over the flat colours.
- **Facings.** MC1 names a building's facing `SW`, `SE`, `NE`, `NW`
  (about a third of buildings have one); mapped to the four right
  angles. Which is which has not been checked by eye: a row of buildings
  may face the wrong way round.

Checks: smoke 3000 frames PASS, campaign walk PASS, and in the contact
test the enemy still finds its routes (three armoured cars reached the
player, the fuel truck drove to its place).

Not done: railroad tiles, minefields, props; walls placed destroyed
(`dwall`, `dhwall`: left out); a unit MC1 parks on a closed cell starts
there here too.

### The films, and Redux HD's own packs (2026-12-23)

The first conversion of the operation film was letterboxed and squashed.
Two causes: Gold's Smacker files are 176x64 with the interlace flag (MC1
shows them at double height, which ffmpeg does not apply), and 14 of the
64 rows are black. The picture is 176x50 shown as 176x100: 16:9.

Better: the Redux HD install has its own upscaled films,
`HD/movies/*.ivf` (AV1, 704x512, no sound; all 102, the pilot clips
included). The operation film is now that picture, cropped to its middle
704x400, with the sound of Gold's file.

What else `HD/` holds (Redux HD's own derived packs; local use only, as
with all MC1 data):

- `audio/music/stereo/MUSICnn.flac`: 40 tunes, bandwidth-extended and
  in stereo (Gold's are 22 kHz mono). **In use**: the 39 tunes MC1's
  `sound.snd` names, as 44.1 kHz stereo ADPCM like Omnitech's own.
- `audio/samples/*.flac`: 1,587 cleaned effects and voice lines, named
  by a hash of the original's format and samples (FNV-1a-64, Redux HD's
  `HD_AUDIO.md`). **In use**: Omnitech's sound paks hold MC1's lines
  byte for byte (8-bit, 11 kHz), so every line of the 29 MC1 pilots and
  the five crews matched; 1401 lines in 35 paks are replaced (38 of
  Betty's 54, 14 effects in `sound.pak`), as 22 kHz 16-bit mono. MC2's
  own pilots (`pilota` to `pilotz`) are not in the pack. This changes
  those voices in every Omnitech campaign, not only this one.
- `terrain.hda`, `overlays.hda`, `relief.hda` (2.5 GB): upscaled ground
  tiles, overlay tiles and relief. Redux HD's own packed format (`MCH2`,
  zstd with dictionaries). The honest source for a far better colour
  map than flat colours: draw MC1's own tiles, upscaled, into ours.
  Needs a reader for the format.
- `maps.hda`, `menus.hda`, `sharp.hda`, `icons.hda`: mission maps,
  menu screens, fonts and icons.
- `mechs/`, `objects/shapes/`, `shapes.hda` (4.4 GB): upscaled sprites.
  No use here: MC2 draws 3D models.
- `Campaigns/`: eight fan campaigns (dh42, exodus-turncoat, lostech,
  lostech-prometheus, prometheus, repulse, xenocide-bengal, xray-dsc), in
  MC1's formats. More missions for the same converter, later.

### The colour map from MC1's own tiles (2026-12-23)

The ground is now painted with MC1's ground and road tiles, from Redux
HD's upscaled pack, laid back flat.

- **The pack format** (learnt from Redux HD's reader, no code copied): a
  `.hda` archive has the magic `MCH2`, a 64-byte header, a packed table
  (folders, streams, entries, then "facts" records) and the entries'
  names at the end. Streams are zstd, some against dictionaries in
  `dicts.hdd`. Python 3.14 reads it with its own `compression.zstd`
  (WSL has it; no download). An entry is an `.hdf` frame: `MCHD`, a
  16-byte header, then BC7 blocks at three times the original size,
  which Pillow decodes as a DDS.
- **Which picture is which tile.** `terrain.hda`'s facts record 2 gives,
  for each tile number of the tile set, the hash its frame is stored
  under, its original size and its hot spot; `overlays.hda`'s record 3
  the same for overlays. Mission 1 uses 484 ground tiles and 64
  overlays; all were found.
- **Laying a tile flat.** MC1 draws the quad south-east of a vertex as a
  picture with the vertex at its hot spot. One tile east is (+112,
  +64.5) original pixels on its screen, one tile south (-112, +64.5),
  one elevation level 23.5 up (measured from the tiles' heights: flat
  224 x 129, each level of slope adds 23 or 24). So each point of the
  top-down map knows where in its tile's picture it was drawn, slope
  included, and takes that pixel. Seams, shorelines, cliffs and roads
  line up, which checks the numbers.
- **Overlays** painted the same way: roads, runway, railroad, bridges.
  Forests and walls are not painted: they are 3D objects here.
- **Size.** 3072 pixels for a 120-vertex map (25.6 a tile; Omnitech's
  own largest maps are 3072 and 4096). The tiles are brightened by 1.4:
  MC1 painted for a dark screen. The value is a first guess.
- The upscale itself is mostly lost at this size (a tile edge is 158
  original pixels, 25.6 here); what counts is that it is MC1's art.
- Not done: the same for the 180-vertex maps (4608 pixels at this
  scale, more than any Omnitech map: needs a try on the Quest, or a
  smaller scale); `relief.hda` (normal maps, unused); tiles outside
  the diamond are painted too, then dimmed.

### Forests, cliffs and the waterline, seen in the engine (2026-12-24)

Looked at with headless screenshots (a bench scenario with fixed camera
keys, `ArenaX`/`ArenaY` 0 so the keys are map positions).

- **Forests.** Six trees a forest tile (it was two), one in each sixth
  of the tile, and the forest floor painted dark green, so a wood reads
  as one closed mass. Mission 1 has 6164 trees (it had 2740). That was
  too many for the Quest and was cut the same day: "Forest density" in
  the next but one section has what is built now.
- **Cliffs.** MC1's cliff tiles rise two levels, as many ordinary slopes
  do: they are cliffs by their picture and their closed cells, not by
  height. So a faithful height map has no cliffs. Here the step is kept
  sharp (no smoothing at cliff vertices), its top raised and its foot
  dug in by 50 units each, fading over two vertices. A cliff tile now
  rises about 157 units across its 128 (51 degrees; other tiles: median
  15), and MC1's painted rock face lies on the drop.
- **Relief shading.** MC1's tiles carry its own light but not this added
  relief, so the painted map gets half the 3D shading.
- **The waterline was a tile out.** Water is a tile's, heights are a
  vertex's: a vertex is now under water only with water on all four
  sides, and on the shore line with water on some, so the 3D water ends
  where the painted water does.
- **Units on closed ground.** An enemy unit MC1 parks on ground it
  closes is moved to the nearest open tile.
- **Slope closes nothing.** The rebuild runs with the cliff angle at 89
  degrees: MC1's own passable bits are the only authority, and the
  deeper cliffs close no cell MC1 leaves open.
- **The fuel truck** (it stayed put in one contact test): nothing was
  wrong. Its brain waits for a player unit within 120 units of (322,
  1150), then drives a route; with a mech started on that spot it
  drives it as before. In that test nobody had stepped there.
- A trap met: the spike engine binary the move-data rebuild needs draws
  black with today's shaders. Screenshots and smoke use the current
  engine; only the rebuild uses the spike's.

### The painted map looked tiled (2026-12-24)

Three causes, each fixed in the converter:

- **Steps of brightness from tile to tile.** MC1 lights each tile by its
  slope. Each tile is now brought to the smoothed brightness of the
  tiles of its own ground around it, and the 3D shading (0.7 of it)
  gives the slopes their light.
- **Seams.** The ground is blurred a little across each tile edge (roads
  are laid on afterwards and stay sharp).
- **The same tile in rows.** A flat tile of one ground, with only its
  own ground around it and no overlay, is turned or flipped at random.
  Slopes, shores and road tiles have a right way round and are left.
  Plus a slow drift of brightness over the map.

Also: an overlay the editor's table does not name is painted too (on
mission 1 these are road junctions, which had left gaps in the road).

### The other missions on 120-vertex maps (2026-12-24)

26 of MC1's 42 missions are on 120-vertex maps (16 of the original
campaign, 10 of the expansion). 25 now build into the campaign `mc1gold`,
one a group, in MC1's order, and each loads and runs 1000 frames headless
(desktop GL, llvmpipe); the campaign walk passes. What the sweep over
them found, none of which mission 1 could show:

- **Forest density.** Six trees a forest tile gave up to 31,000 trees on
  a map and the Quest's frame rate suffered on mission 1 already. Decided
  (user, 2026-12-24): forests stay closed, as MC1's missions are built
  around them; trees stand four a tile on the rim of a wood (a tile with
  open ground beside it) and one a tile inside. Mission 1: 3,234 trees;
  the most on any map is now about 12,000.
- **Purchase lists.** `build_mission.py` wants one stock purchase file
  that sells every listed mech, and for 15 missions Omnitech has none.
  The list is cut to what the best-matching Omnitech file sells, and
  vehicles on the player's side are not on it (`mc1_purchase.py`).
  MC1's own purchase lists per mission are still not read.
- **`Patrol` is hidden.** Omnitech's core brain library has an order
  named `patrol`, which hides the orders library's `Patrol` that MC1's
  patrol brains call (the script compiler then reports incompatible
  types). A copy of the function in the brain meets the same clash over
  the `position` type. So the build adds one function to the game
  directory's `orders.abx`, `m1Patrol`, which only calls the library's
  own `Patrol`, and the converted brains call that. This is a change to
  an Omnitech data file (one function added, nothing else touched).
- **The expansion's named buildings** are in includes of other names, so
  the brain tool found none: it now reads the extract's fully expanded
  script.
- **One catalogue per mission** for the campaign build: every mission is
  on its own copy of one template, and `build_campaign.py` keys a map's
  buildings by the map's name.
- **Left out:** the expansion's operation 2 mission 2. Its enemies do not
  exist at the start (the mission script brings them in) and its
  objectives (capture salvage rigs) are not read, so nothing could win
  it.
- **Not done by these builds:** objectives are fully read on 7 missions
  only; the others play, with "destroy all enemy forces" standing in
  where no primary objective was read. Units the mission script creates
  later are missing everywhere. Only the first operation's film is in.
  The 16 missions on 180-vertex maps are not converted.
- Size: about 28 MB of colour map a mission, 700 MB for the 25.

### Mission scripts: MC1's own run (2026-12-24)

**Each mission now runs MC1's own mission script**, nearly as written, so
objectives, reinforcements, alarms and timers are MC1's and not a guess at
them. All 25 missions on 120-vertex maps compile and run 3000 frames
headless (desktop GL, llvmpipe) without a script error or an early end.

Why it works: Omnitech still ships MC1's script library (`miscfunc.abx`:
`isDead`, `inHotSpot`, `VehicleID` and the rest) and MC1's constants
(`misconst.abi`), and this engine has nearly every MC1 built-in. What the
translator (`mc1_script.py`, with `mc1_ids.py` and `mc1_apply.py`) changes:

- **Objectives.** Here an objective is decided only by its own conditions
  in the mission file: `setObjectiveStatus` writes an array nothing reads,
  and a script has no other way in. So each MC1 objective is one "capture
  this building" objective on a hidden building of the enemy's in the
  map's corner, outside the playable area, with a second hidden building
  as its failure condition. The script's
  `setObjectiveStatus(n, SUCCESS or FAILED)` becomes "give that building to
  the player". No engine change.
- **Buildings.** `getTerrainObjectPartID(block, vertex)` becomes the
  converted building's own cell. A building the script names that was not
  converted reads as 0, which MC1's library takes as destroyed (below).
- **Unit numbers.** MC1 counts 32 groups a commander, this engine 16, and
  the player's lances start at 16, not 1. Unit ids in the script and the
  brains are renumbered, and three library functions get twins that count
  the engine's way. (The brains carried over earlier used MC1's numbers:
  wrong until now.)
- **Units created later.** The engine's `objectCreate` cannot work: it
  looks the unit up through a search that passes over units that do not
  exist. Every other call on such a unit fails the same way, so "alive
  until created and killed" read as dead and a mission won at once. The
  units are therefore in the mission from the start, asleep in the map's
  corner, and "create" moves one to its place and wakes it. Data only; the
  engine fault is noted under "Open questions".
- **The mission's own units on the player's side** (an APC to escort, a
  mech to link up with, allied convoys). A lance from the mech bay replaces
  the mission file's player units, so these are allied units (team 2), and
  the script gives each to the player once MC1 has it awake.
- **Sound, music, voice.** MC1's two objective tunes play (tunes 44 and 45
  here) and the mission's tune returns after 30 seconds. The alarm, orbital
  gun and HPG sounds are at MC1's numbers in Omnitech's table; the alarm is
  held to once in four seconds. Betty's timer warnings and "secondary
  failed" are kept. Left to the engine, which does them itself: Betty on an
  objective's end, and the tune at the mission's end (Omnitech's, not
  MC1's). There are no scripted pilot lines to carry.
- **Dropped:** potential contacts, building names and salvage lists (MC1's
  numbers mean other things here), and trains.

**Buildings a script names that have no converted building.** Checked one
by one; none breaks a mission.

- Not on MC1's own map, in 11 missions: leftovers of the mission editor
  (mission 6 names a gate control and its gate where the map has neither).
  MC1 reads a missing building as destroyed and so does this engine, so the
  script takes the branch it always took.
- On the map, not converted: a street lamp, two fountains, an ash vent
  (their side is set, nothing more); five gates and a barrel stack that the
  script destroys at the start (open gaps, as in MC1, but no wreckage is
  drawn); and the extraction marker of operation 2 mission 1, which the
  script only uses to reveal the map around it.
- Two generator types and a repair bay had no name in the editor's table
  and were skipped; scripts test them for "destroyed", so they are converted
  now.

**Trains.** MC1's trains move: an engine unit and cars that follow the
railroad tiles, driven by `SetTrainSpeed`. Two missions have one: operation
2 mission 5 (destroying it is the objective; a 180-vertex map) and
operation 4 mission 1 (scenery that the script speeds up and stops). This
engine has no trains. The user chose a real engine feature; it is specced
and built separately (`TRAINS.md`).

**Not verified:** a mission played through to its end with the script
deciding it; GLES; the headset.

### The 16 missions on 180-vertex maps (2026-12-24)

All 16 convert, build into the campaign and run 1500 frames headless
(desktop GL under llvmpipe) under their own MC1 scripts, with no objective
decided at the start and no script error. The campaign file lists 41
missions in MC1's order. Done in a session of its own on a local branch
cut from the spike; its tools join the spike.

**The engine takes a 180-vertex map as it is.** No engine change.

- `terrain.cpp` logs "This map size NO longer supported" for 180, but
  that is a log line only and the map loads. Omnitech ships two 180 maps
  of its own, and one of them is the template `.pak`.
- The colour map must be a multiple of 256 pixels.
- Limits checked against the 16: special areas, global map areas and
  doors all have room (440 to 732 areas, 480 to 660 doors, against
  10,000). 180 is the largest side the cell grid allows (720 cells).

**What in the tools assumed 120:** the template `.pak` (now picked by map
side), the parking spot for units the script creates later (now worked out
from the map side), and folder names written into the build scripts (now
taken from the environment, so two sessions can build side by side).

**Found on the way:**

- **Allied units are on the player's team in this engine.** Stock 2001
  code in `Mission::init` moves every team-2 unit to team 0 in single
  player, so MC1's allied side is always empty here and every script test
  on it answered wrongly ("all dead" true at the start). Decided (user,
  2026-12-24): the engine stays as it is and the scripts are rewritten,
  each test on the allied side becoming the same test over the allied
  units' own ids. Three of the first 25 missions change for this
  (`m1_0304`, `m1_0501`, `m1x0102`); every other converted file of the 25
  is byte-identical to before. Left as differences: tests on the player's
  side now take in the allied units, a unit that fled the map is not told
  from a live one, and the engine treats allied units as the player's for
  targeting and fog.
- **More than 16 groups a side.** MC1 allows 32 groups a commander, the
  engine 16; `m1_0505` has 21 enemy groups. The converter folds the
  highest-numbered groups into the smallest ones with room, records it,
  and stops if a script or brain addresses units by group (none of the 16
  does).
- **Four unit type constants** the scripts name were not translated
  (mobile artillery, light transport, salvage rig, salvage truck); one
  failed an objective at the start.
- **The train mission (`m1_0205`)** is converted without its train. Its
  script's tests on the cars are held open, so the mission loads and runs
  but its destroy objective cannot complete until trains are wired in.
- `m1_0503`'s script names 112 buildings that have no name in MC1's
  table, and `m1_0507`'s names 292 objects not on the map; neither is
  converted. A few overlay tiles on three maps were not found.

**For the Quest.** A 180 map has 2.25 times the area of a 120 one.

- The colour map stays at 3072 pixels (17 a tile, against 25.6 at 120),
  so texture memory and file size match the 25. At 4608 the gain in
  side-by-side crops was modest for 2.25 times the memory; not run in the
  engine.
- Trees, planted as on the 120 maps: 7,300 a map on average and 16,787
  on `m1_0203`, more than the headset has run. Four maps are above
  10,000.
- The 16 add about 560 MB of game data (the 25 are 785 MB).

**Not verified:** GLES, the headset (being pushed for the user to try),
any mission played to its end, starting a mission from the campaign
screen, and the build with music, voices and films for the 16. `m1_0302`
crashed once while loading (signal 11, no useful backtrace), then loaded
cleanly 18 times and passed four runs; the cause is not known.

## Open questions

- How the hex map spike lands: merged as tools plus a mergeable move-data
  mode, or kept as a local branch the MC1 work builds on.
- What to do with the corners outside MC1's diamond: leave them as open
  ground, or close them (water, or a rim).
- Cliffs. MC1 closes cliff tiles by their type; MC2's move data closes
  ground by slope, and MC1's 22 units a level is far too gentle for that.
  The converter must steepen cliff tiles or mark them some other way.
- Minefields: done in the spike (2026-12-24). MC1 keeps a field in the
  map tile's second word (the 684 mine objects are the editor's record of
  the same fields); `mc1_extract.py` reads it as `map.mines`, and the
  converter sets the same move cells in the mission's `.pak`, where this
  engine holds mines. 11 of the 42 missions have fields, 707 tiles, all
  the Clans'. Decided 2026-12-24: they play by this engine's rules
  (drawn for everyone, set off by either side's units over 35 tons, the
  mod's damage). MC1 hides a Clan field until it goes off, spares the
  Clans' own units and has no weight limit: matching that is engine work,
  kept as a follow-up with the options in the spike's `NOTES-MINES.md`.
  Mine layers under a script lay nothing in either game.
- Allied units: answered for the mission's own units (the allied team,
  joined to the player by the script). `build_mission.py` still has no
  third side: `mc1_apply.py` edits the mission file after it.
- `objectCreate` cannot create: `getObject` finds a unit through
  `findByPartId`, which passes over units that do not exist, so the call
  never finds the unit it is to create (`code/ablmc2_objects.cpp`). No
  stock mission uses it. Worked round in the data; a fix in the engine is
  the user's decision.
- Turrets are linked to the nearest MC1 turret control within 2500 units;
  MC1's own links have not been read.
- Whether MC1's rotation means the same angle in MC2 (units face as MC1's
  number says, unchecked by eye).
- The briefing file's markup; sound sample rates. Neither blocks the
  route.

## Order of work

Done: the extractor (`scripts/mc1_formats.py`, `scripts/mc1_extract.py`,
tests in `scripts/tests/test_mc1_extract.py`), the survey, the first
mission on stock data and again for Omnitech; then, in the spike, 41 of
the 42 missions (25 on 120-vertex maps, 16 on 180) with walls, gates, bridges, cliffs, ground
detail, the colour map from MC1's own tiles, briefing text, voice, music
and films, MC1's unit brains and MC1's mission scripts (the sections
above).

Still to do, in this order unless a playtest says otherwise:

1. The user plays converted missions on the Quest; what they see ranks
   the rest. No mission has been played to its end under its script.
2. The one mission left out (`m1x0202`), and the trees on the four
   180-vertex maps with more than 10,000 if the Quest's frame rate
   suffers.
3. Trains (two missions): the engine has none. They are a piece of work
   of their own (draft PR 400, branch `feat/trains`, with its spec
   `TRAINS.md`); once it lands the converter writes the track and
   translates `SetTrainSpeed`.
4. MC1's own purchase lists per mission, the other
   operations' films, the win and loss tunes.
5. The converter out of the spike and into `scripts/`, with tests, once
   the hex map spike's back end has a home on `pi-port`.
