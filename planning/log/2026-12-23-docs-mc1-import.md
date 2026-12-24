# 2026-12-23 docs/mc1-import

Feasibility study for importing MechCommander 1 (Gold) campaigns:
`planning/future-features/MC1-IMPORT.md`, with `scripts/mc1_extract.py`
(and `mc1_formats.py`), which reads a mission out of the user's own copy of
the game as JSON. Decided the same day: each mission on its own converted
map, for the Omnitech mod. The first mission was converted on the local
spike branch `spike/mc1-map`: won headless on stock data (desktop GL), then
rebuilt for Omnitech (smoke and the campaign's logistics walk pass headless on
desktop GL) and put on the Quest with MC1's briefing text, music and operation
film. All 42
missions were surveyed; what converts and what does not is in the spec.
MC1's own unit brain scripts run in the engine through Omnitech's copy of
MC1's orders library; mission 1 uses them. PR #397.

## Walls, MC1's passability, ground detail, the HD films (2026-12-23)

- Converter (spike, local): wall pieces from wall tiles, gates linked to
  their controls, bridge tiles as causeways, MC1's own passable bits
  (cliffs, forests, the corners) into the move data, ground detail,
  building facings. Mission 1: 26 wall pieces, 74% of cells closed.
- The operation film was squashed and letterboxed: Gold's Smacker files
  are shown at double height and carry black rows. Now Redux HD's own
  upscale (`HD/movies`, 704x512 AV1) with Gold's sound, 704x400.
- Checked headless on desktop GL (llvmpipe): smoke 3000 frames, the
  campaign walk with the film, the contact test. Not checked: GLES, the
  headset (pushed for the user to try), facings by eye, gates (none on
  mission 1).
- Spec: what else Redux HD's `HD/` folder holds (stereo music, cleaned
  voices, upscaled ground tiles).
- Redux HD's audio swapped in (local data only): 39 stereo tunes, and
  1401 cleaned voice lines matched by hash into 35 of Omnitech's sound
  paks. Loads and runs headless (dummy audio); nobody has listened yet.
- The colour map is painted with MC1's own ground and road tiles from
  Redux HD's pack (a reader for its `.hda` archives, each isometric tile
  laid back flat), 3072 pixels. Smoke 3000 frames and the campaign walk
  pass headless; not yet seen in the engine by anyone.
- 2026-12-24: denser forests (six trees a tile, dark floor), real
  cliffs (MC1's are two levels high and cliffs only by their picture, so
  the step is sharpened and deepened), the waterline moved to where the
  water is painted. Seen in headless engine screenshots.
- 2026-12-24: the painted map no longer looks tiled (tile brightness
  evened out, seams softened, plain tiles turned at random, road
  junctions painted). The fuel truck was a false alarm: its trigger
  had not fired in that test.
- 2026-12-24: the other missions on 120-vertex maps: 25 of 26 build
  into the campaign and each runs 1000 frames headless. Forests thinned
  to a dense rim and one tree a tile inside (the Quest's frame rate).
  Found on the way: purchase lists Omnitech cannot sell, `Patrol` hidden
  by the core brain library's order of the same name, the expansion's
  named buildings.
- 2026-12-24: MC1's own mission scripts run, nearly as written, in all
  25 missions: objectives through hidden buildings the script hands
  over, units renumbered for this engine's 16 groups a commander, units
  the script creates later parked asleep in the map's corner (the
  engine's `objectCreate` cannot find a unit that does not exist), the
  mission's own friendly units as allied units the script gives to the
  player, MC1's objective tunes, alarms and Betty timer warnings. Each
  mission runs 3000 frames headless on desktop GL; on mission 5 the
  created units were seen to arrive. No mission has been played to its
  end under its script; GLES and the headset not checked (pushed for
  the user to try).
- 2026-12-24: licence notes: the game is reported as freeware since
  2006 but no terms from Microsoft were found, so converted content
  stays local. Trains move in MC1 (two missions); real trains are a
  separate piece of work.
- 2026-12-24: the PR tidied for review. The extractor shares its packet
  table reader with `pakfile.py` and its LZ decoder with
  `mc2x_import.py` (one copy of each), names a broken archive, and
  refuses a mission with a unit kind it does not know or a part it
  counts but lacks. A drop zone has the slots its `NumSlots` says, as
  MC1 reads it (nine missions' extracts change). Checked against the
  game: the same 42-mission list, and every other field of all 42
  extracts unchanged. The spec's status and order of work brought up to
  date.
- 2026-12-24: the 16 missions on 180-vertex maps convert and run 1500
  frames headless on desktop GL (a session of its own, local spike
  branch): 41 of 42 missions in the campaign. No engine change. Allied
  units are on the player's team in this engine, so scripts' tests on
  the allied side are rewritten per unit (the user's decision). The
  train mission runs without its train. Written into the spec.
