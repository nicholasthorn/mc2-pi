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
- **The map is the hard part.** MC1 draws pre-rendered isometric tiles; MC2
  draws a 3D height field under one large colour map. The heights convert;
  the look does not, and has to be made anew.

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
| Ground look | tile id and overlay id per quad, into pre-drawn isometric tile art | terrain type per vertex, a colour map texture, optional splat materials | **none** for the art. A new colour map is painted from the tile and overlay classes (grass, dirt, concrete, road, water) with MC2's own materials |
| Roads, bridges, walls, forests | overlay ids, and `.bdg` records (bridge, forest, wall kinds) | overlays in vertex data, bridge and wall objects, tree objects | **lossy**: a table per id |
| Buildings, trees, turrets, gates | `terrain\<map>.obj`: 11-byte records (type, pixel offsets, vertex, block, damage), no rotation | 40-byte records (type, x, y, rotation, damage, team, parent) | **lossy**: positions convert (pixel offsets to world units by a known formula); each MC1 type is mapped to an MC2 building of the same role. Appearance differs |
| Passability, line of sight | `.dat` per-tile cell bits; `.gmm` path graph | per-cell `MapCell` and the global map, in the mission `.pak` from packet 4 on | **rebuild**: derived data. This tree has no tool that makes it (MISSION-AUTHORING.md, gap 1); the engine code that computes it is in `mclib/move.cpp` |
| Map size | blocks of 20 vertices, any count | side of 60, 80, 100 or 120 vertices expected (`mclib/terrain.cpp`) | **check with data**: a map of another size is padded |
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

### B. Convert the MC1 maps to MC2 terrain

A converter writes a real MC2 mission `.pak` from `terrain\<map>.*`:
heights, terrain types, a painted colour map, mapped buildings, rebuilt move
data. The mission's own positions, patrol points and objective areas are
then used as they are.

- For: the missions are the MC1 missions, on their own ground. Positions in
  scripts stay valid. The result is also a terrain pipeline for new maps,
  which MISSION-AUTHORING.md lists as out of scope for lack of one.
- Against: three unknowns, each of which can sink it: (1) move data has to
  be rebuilt, which needs either a port of the editor's build step to a
  headless tool or an engine mode that runs it and saves the result; (2)
  the look, from a table of MC1 tile classes to MC2 materials, will be
  plain next to hand-painted stock maps; (3) the building mapping, about
  200 MC1 object types to judge.

### C. A first, B as a spike (recommended)

1. Build the extractor (needed by both routes) and prototype route A on the
   first mission.
2. Spike route B on that same mission's map: heights and objects only,
   passable everywhere, to see the ground in the engine and in the headset.
3. Decide on B's full cost with that in hand.

## Effort

Rough, in working days of agent sessions with the user reviewing. To be
revised once the data has been read.

| Piece | Days |
|---|---|
| MC1 FST and LZ readers, mission extract, tests | 2 to 3 |
| Unit, pilot and weapon mapping table | 1 to 2 |
| Objective classifier from generated ABL | 2 to 3 |
| Route A, first mission, built and smoke-run | 1 |
| Route A, each further mission (map choice, spec, voices wired, smoke) | 0.5 to 1 |
| **Route A, whole campaign (about 42 missions)** | **25 to 40** |
| Route B: height and object conversion (the spike) | 3 to 5 |
| Route B: move data rebuilt headless | 5 to 10, the riskiest item |
| Route B: colour map, overlays, roads, water, tac map | 5 to 8 |
| Route B: building mapping table | 3 to 5 |
| Route B, each mission once the pipeline works | 0.5 |
| **Route B, whole campaign** | **40 to 60**, with a real chance the look is not good enough |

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
- Whether Omnitech's unit table is acceptable as the target for chassis
  stock MC2 lacks (it may not ship in a release; converted MC1 content may
  not either, so this may not matter).

## Order of work

1. Get the data; check the open questions above against it.
2. `scripts/mc1_extract.py` with tests on synthetic fixtures (no MC1 bytes
   in the repository): FST, LZ, mission `.fit`, terrain files, to a JSON
   mission extract.
3. Mapping tables; objective classifier.
4. First mission by route A; `scripts/smoke.sh` on desktop GL.
5. The route B spike on its map.
6. The user decides the route for the rest.
