# Importing MechCommander 1 campaigns

Written 2026-12-23 as a feasibility study. Status: **formats read from
source, not yet checked against game data; no prototype yet.** No copy of
MechCommander Gold was on the machine when this was written, so everything
below marked "source" comes from reading
[MechCommanderRedux](https://github.com/RevenantBob/MechCommanderRedux)
(a C++ reconstruction of MechCommander Gold that ships no game data), set
against this tree's readers (`mclib/`, `code/mission.cpp`,
`code/objective.cpp`, `code/objmgr.cpp`). Redux has no licence file: it is a
reference for the formats here, and no code is copied from it.

## Problem

MechCommander (1998) and its Gold expansion (1999) have a campaign of about
30 missions plus about 12 in the expansion (counts from memory, to be
checked against the campaign files). MC2's engine descends from MC1's, so
much of the data has the same shape. Can those missions be played in this
port, and how much of each survives?

## The short answer

- **MC1 missions cannot be loaded as they are.** The archive format, the
  terrain, the object lists, the objectives and the unit brains all differ.
- **A converter is feasible** for everything that is text or geometry:
  forces, positions, objectives, briefings, sound. The two engines share
  the map grid (128 world units per vertex, 3 by 3 movement cells per tile,
  origin at the map centre, +Y north), so MC1 positions should mean the
  same thing in MC2 without scaling (source; check `MetersPerVertex` in the
  retail terrain files).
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
| Mission `.fit`: `[PartN]`, `[WarriorN]`, groups | `ObjectNumber`, `ControlType`, `ObjectProfile`, `Pilot`, `PositionX/Y`, `Rotation`, `TeamId`, `CommanderId` | the same core keys, plus `CSVFile`, `VariantNumber`, colours, `squadNum` | **lossy**: positions and sides carry over; each unit and pilot is mapped to one MC2 has |
| Mechs, vehicles, weapons | `profiles\*.fit`, component ids into `compbas.csv` | `.csv` per chassis with variants | **lossy**: a mapping table by name and tonnage. MC2 stock lacks several MC1 chassis and has no Elementals; the Omnitech table covers more. Unmapped units are reported, not swapped silently |
| Pilots | `warriors\*.fit` skills and traits | `warriors\*.fit` | **lossy**: skills map; MC1's pilots are not in MC2's string table, so they get stock pilots or new entries |
| Objectives | `[ObjectiveN]` holds only name, type, timer, points, radius; the logic is in the mission's ABL script | `[Team0ObjectiveN]` with typed conditions and actions (`code/objective.cpp`) | **re-author**, helped: the editor-generated script has one recognisable block per objective, so most can be classified (destroy, capture, reach, protect, timed) into `build_mission.py` kinds |
| Mission script `.abl` | same language, plain modules | same language plus `fsm` | **lossy**: of 195 MC1 built-ins, 144 exist in MC2 by name (parameters not yet compared), 51 do not |
| Unit brains (`warriors\*.abl`) | modules driven by mode, action and phase calls | MC2 brains (`corebrain`, FSMs) | **re-author**: most of the 51 missing built-ins are brain calls. Use `build_mission.py`'s brains (guard, wave, convoy) |
| Elevation | `terrain\<map>.elv`: per vertex, one byte, times `MetersPerElevLevel` (22 in the editor's template) | per vertex float in the mission `.pak` packet 0 | **direct** in principle: MC1's coarse steps give terraced ground, to be smoothed |
| Ground look | tile id and overlay id per quad, into pre-drawn isometric tile art | terrain type per vertex, a colour map texture, optional splat materials | **none** for the art. A new colour map is painted from the tile and overlay classes (grass, dirt, concrete, road, water), as `hexmap2.py` paints one from hex terrain, with ground detail on top |
| Roads, bridges, walls, forests | overlay ids, and `.bdg` records (bridge, forest, wall kinds) | overlays in vertex data, bridge and wall objects, tree objects | **lossy**: a table per id |
| Buildings, trees, turrets, gates | `terrain\<map>.obj`: 11-byte records (type, pixel offsets, vertex, block, damage), no rotation | 40-byte records (type, x, y, rotation, damage, team, parent) | **lossy**: positions convert (pixel offsets to world units by a known formula); each MC1 type is mapped to an MC2 building of the same role. Appearance differs |
| Passability, line of sight | `.dat` per-tile cell bits; `.gmm` path graph | per-cell `MapCell` and the global map, in the mission `.pak` from packet 4 on | **rebuild**: derived data. The hex map spike's engine mode does it (`MC2_REBUILD_MOVE`, in `code/mission.cpp` on `spike/hex-movedata`, marked not for merging), from slope, overlays and object footprints as the 2001 editor did. It is not on `pi-port` |
| Map size | blocks of 20 vertices, any count | side of 60, 80, 100 or 120 vertices expected (`mclib/terrain.cpp`) | **check with data**: the spike writes into a template `.pak` (stock 120 vertices, Omnitech 180), so an MC1 map takes the template that holds it and is padded to it |
| Campaign order | linear list of scenarios in a campaign `.fit`, operations, movies | groups with `MissionCount`, `NumberToComplete` | **direct**: a linear campaign is the simple case of `build_campaign.py` |
| Purchasing, salvage | master file plus one purchase file per mission | purchase file per group | **lossy**: lists convert through the unit mapping |
| Briefing text | a text file per mission | `Blurb2` and objective text | **direct** (local only: it is their text) |
| Briefing and radio voice | RIFF WAVE packets in sound paks, `radio.csv` | wav, played by the stock hooks | **direct**: extract and wire in, as the Desert Fox voices were. This is the part playtests valued most |
| Pilot videos, cutscenes | Smacker `.smk` | this port's movie path | **lossy**: transcode with ffmpeg; 1998 resolution |
| Music | streamed wav | wav | **direct** |
| Tactical map image | `.tga` per map | generated from the colour map | **rebuild** |
| MC1 rules | sensors, jump jets, artillery, mines as MC1 has them | MC2's rules | **none**: converted missions play by MC2's rules, and balance shifts |

## Routes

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
  work (about 200 MC1 object types to judge, from memory of the game, to be
  counted from the data). The ground will look like the generated Strikers
  maps, not like hand-painted stock maps.

### C. B on the first mission, A as the fallback (recommended)

Revised 2026-12-23 once the hex map spike was pointed out: with terrain
and movement data already solved there, B is the main route and A is what
a mission falls back to when its map will not convert well.

1. Build the extractor (needed by both routes).
2. Convert the first mission's map with the spike's back end, place its
   forces from the `.fit`, and run it headless.
3. Look at it in the engine and the headset; decide whether the look is
   good enough for the rest.

## Effort

Rough, in working days of agent sessions with the user reviewing. To be
revised once the data has been read.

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

## Open questions

- **The data.** Which copy of MechCommander Gold the tools read. The
  Resurgence package on ModDB is an engine plus community campaigns and
  says the Gold data is supplied separately.
- Retail values of `MetersPerVertex`, `MetersPerElevLevel`, and the map
  sizes.
- Which FST holds what; the briefing file's markup; sound sample rates.
- Whether the 144 shared ABL built-ins take the same parameters.
- MC2 mission `.pak` packet 3, not identified in this read.
- How the hex map spike lands: merged as tools plus a mergeable move-data
  mode, or kept as a local branch the MC1 work builds on.
- Whether Omnitech's unit table is acceptable as the target for chassis
  stock MC2 lacks (it may not ship in a release; converted MC1 content may
  not either, so this may not matter).

## Order of work

1. Get the data; check the open questions above against it.
2. `scripts/mc1_extract.py` with tests on synthetic fixtures (no MC1 bytes
   in the repository): FST, LZ, mission `.fit`, terrain files, to a JSON
   mission extract.
3. An MC1 front end for the hex map back end, on a branch off
   `spike/hex-movedata` until the user decides how that spike lands.
4. Mapping tables; objective classifier.
5. First mission on its own converted map; `scripts/smoke.sh` on desktop GL.
6. The user decides the route for the rest.
