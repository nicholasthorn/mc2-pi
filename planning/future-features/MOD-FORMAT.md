# Mod folders: `mods/<id>/mod.json` and a layered resolver

Status: built 2026-12-13 (step 4 of `REMASTER-ALIGNMENT.md`, section A); see
"Results" at the end.
Modelled on the Vulkan remaster at `c5bc87466` (`mclib/vfs.*`,
`mclib/campaign_mods.h`, `tools/mc2_modlint/modlint_manifest.h`,
`docs/modding-guide.md`), re-implemented here: none of their code is copied.

## Problem

A mod or a fan campaign runs on this port only as a whole game folder of its
own (`~/gd-mco` for MechCommander Omnitech, `~/gd-mc2x` for MC2X): the stock
FSTs, the mod's loose `data/` tree over them, the mod's own `art.fst` /
`tgl.fst` in place of stock's, its `prefs.cfg` (texture sizes) and its
`mc2res.dll` (string table). Every mod is a copy of the game. The remaster
keeps one game folder and puts each mod in `mods/<id>/` with a `mod.json`;
their data-only mods (Magic Brain, gamesys tweaks) and their campaign imports
assume that layout.

## What changes

A game folder may hold `mods/<id>/` folders. One of them can be made the
**active mod** for a run; it and its dependencies are read before the game
folder itself. With no active mod nothing changes: no file is looked up
anywhere new, and a whole-folder install such as `~/gd-mco` keeps working as
it does today.

### `mod.json` (the remaster's schema)

```json
{
  "schema": "mc2-mod/1",
  "id": "omnitech",
  "name": "MechCommander Omnitech 6.28",
  "version": "6.28",
  "type": "campaign",
  "dependencies": [],
  "description": "..."
}
```

- `id`: lowercase token, `[a-z0-9][a-z0-9._-]*`. It should equal the folder
  name; when it does not, the folder name is what selects and finds the mod,
  as in theirs, and a warning is logged.
- `dependencies`: ids of other mods in `mods/`, highest priority first.
- `schema`, `name`, `version`, `type` (`assets`, `campaign`, `dependency`),
  `description`: read and logged; unknown keys are ignored, so their
  `capabilities`, `env`, `hidden`, `radioGroup` do no harm.
- No `mod.json`: the folder name is the id and it has no dependencies (theirs
  does the same).

### Selecting the mod

Their names, so their launcher's way of starting the game works here too:

- `MC2_ACTIVE_MOD=<id>`: the active mod.
- `MC2_MOD_DEPS=<id>,<id>`: extra layers below the active mod's own
  dependencies, highest first, comma or semicolon separated. With no active
  mod these still mount over the base game (their "stock + add-ons" mode).
- Ours as well: `-mod <id>` on the command line, the same as
  `MC2_ACTIVE_MOD` (the flag wins when both are given).

Their in-game mod picker (`ModDeps` in `options.cfg`) is not part of this
step; it needs the Game Rules screen (`REMASTER-ALIGNMENT.md` item 16/17).

### Load order

First match wins:

1. the active mod,
2. its `dependencies`, each followed by its own dependencies (depth first,
   as their `expandDependencies`: a dependency always ends below every mod
   that needs it, moving down if it was listed higher; cycles end),
3. the `MC2_MOD_DEPS` layers not already listed,
4. the game folder (loose files, then the FST archives `system.cfg` lists).

A missing dependency is logged and skipped, not fatal (theirs does the same).
The order used is logged once at start:
`[mod] load order (lowest to highest priority): base < dep < active`.

### What a layer can replace

The remaster maps only `mods/<id>/data/` onto `data/`. Ours maps the whole mod
folder onto the game folder, for reads:

- `mods/<id>/data/...` replaces `data/...`: the same as theirs, so their mods
  work unchanged.
- `mods/<id>/<name>.fst` replaces the game folder's FST of that name as a
  whole archive (what `~/gd-mco` does by copying Omnitech's `art.fst` and
  `tgl.fst` over stock's). An FST the mod does not carry stays stock's.
- `mods/<id>/prefs.cfg`, `mc2res.dll`, `mc2xres.dll`: the mod's texture
  sizes and string table.
- `mods/<id>/data/objects/movobj_add.fit` adds to the object types and
  replaces nothing: the format of Omnitech's `movobj.fit` (a block per type
  number: `l ObjectTypeNum`, `st CSVname`), read from every layer, the
  highest first, for a number `movobj.fit` does not have. For a mod that
  brings a few types of its own beside another mod's table (`mods/trains`,
  `TRAINS.md`): pick numbers nobody uses (Omnitech's end at 2703, the table
  at 4095).
- Never from a mod: `options.cfg` (the player's settings, written by the
  game), `system.cfg`, and anything under `data/savegame/`. Writes are never
  redirected: they go to the game folder as today.

This is a superset of theirs: a mod made for the remaster loads the same way
here; a mod that carries FSTs or a string table is ours only (the remaster
would ignore those files).

### Where it is applied

One function, `gos_ResolveReadPath(relative path) -> physical path`, in
GameOS (`GameOS/include/gos_mods.h`, `GameOS/gameos/gos_mods.cpp`: the lowest
layer, so the `mc2res.dll` lookup can use it too). `gos_ModsInit` picks the
layers at the top of `main`, before any game file is read; an active mod that
is not in `mods/` ends the run with exit code 2. It is used by every read of a
game file by relative path:

- `File::open` (read mode) and `fileExists` (`mclib/file.cpp`),
- `FastFile::open` (`mclib/ffile.cpp`), so `system.cfg`'s FST list resolves
  through the layers,
- the string-table DLL lookup (`GameOS/gameos/gameos_res.cpp`),
- films (`code/mc2movie.cpp`, through `findFile`: the decoder streams the file
  from disk itself),
- `gos_OpenFile` reads, `gos_FileSize`, `gos_FileExists` and the sound
  loader (`gosAudio_CreateResource` for a streamed file), which open by path.

Each lookup is one `stat` per layer; nothing is indexed or cached, so a file
added to a mod while the game runs is seen at its next open.

Caches the game derives from what it read stay out of the game folder in a run
with mods, so a stock run never sees them. A binary shape or animation
(`msl.cpp`) goes beside the `.ase` it was made from, in that file's layer
(`gos_CachePathBeside`): two mods that share a dependency share it, and a change
of dependency leaves none behind. One made from the game folder's own `.ase`
goes to the game folder.

Terrain transitions (`.txm`, and the `.lst` that names a mission's) are painted
from many files, so they go in `mods/<top layer>/cache/terrain-<number>/`. The
number stands for the tiles, masks, overlays, `textures.fit` and
`textures.fst` of the mods and the game folder, and the texture size
(`mclib/terrain_cache.h`): another dependency or an edited tile gives another
folder, and switching back finds the old one. A file counts as edited when its
size, its date or the disk's own record of its last change differs
(`gos_FileStamp`), so copying a mod again paints its transitions once more.
`mods/<id>/cache/` may be deleted at any time. A `.lst` in
`data/textures/`, the game's or a mod's own, is used as long as no mod above it
has any of those files, even if a tile has changed since it was painted: delete it
then. Builds before 2026-12-22 saved theirs there, in the
active mod's `data/textures/`; those now count as the mod's own, so delete them
from a mod that did not ship with any.
(The remaster only logs such writes.) Other writes go to the game folder as
before.

**A model's `.ase` and `.tgl`.** The one in the higher layer is used, whichever
is newer (`mclib/derived_file.h`): a mod may ship either. Within one layer a
`.tgl` older than its `.ase` is made again, as in the game folder; for
animations (`.agl`) the `.ase` in the same layer is always read. Builds before
2026-12-22 saved the `.tgl` of a dependency's `.ase` in the active mod's own
`data/tgl/`; it now counts as that mod's, so delete it after editing the `.ase`.

**A film and its sound.** A film (`data/movies/<name>.mpg`) plays the separate
`data/sound/<name>.wav` when there is one, else its own sound. In a mod, a
`.wav` in the film's own layer or a higher one is played as before, so a mod can
also replace the sound of a stock film alone. A `.wav` from below the film's
layer was made for the film the mod replaces: it is played only when the mod's
film has no sound of its own (`mclib/film_source.h`).

**MC2X's file names.** wolfman-MC2X renamed some files the game opens by name
(`compbas.csv` is `mc2xcomp.csv`, `mcl_<x>.fit` is `mc2x_<x>.fit`; the list is
in `mclib/mc2xart.cpp`). The two names count as one file: the one in the higher
layer is used. When one mod has both, or without mods, stock's name comes first
and MC2X's is used only when stock's is missing. This compares loose files: as
with any other file, a loose one hides one in a `.fst`, whatever the layers.

Directory listings (`FindFirstFile`) are not layered, with one exception:
the campaign list (`campaigncatalog.cpp`) also lists `data/campaign/` in each
mod layer (`gos_ModLayersOf`), so a campaign mod shows up under New Campaign.
The multiplayer map list, insignia and multiplayer variants show the game
folder's files only, so a mod cannot add to those lists yet. Files read by
name are layered.

File names in a mod are lowercase, as in the game folder: `File::open`
lowercases the path it looks up, so on Linux a listed `Thorin.fit` would not
open. `build_campaign.py` and `make_mod.py` write lowercase names.

Absolute paths, and paths outside the game folder, are not resolved. With no
active mod and no `MC2_MOD_DEPS`, `gos_ResolveReadPath` returns its argument
unchanged without touching the disk.

### Saves

Saves stay in the game folder's `data/savegame/`, as in theirs. A save made
with a mod active needs that mod active to load (its units and missions come
from it). The save format is unchanged. Per-mod save folders are not part of
this step.

## Pure logic (unit tested first)

`GameOS/gameos/utils/mod_layers.{h,cpp}`, no SDL or GL:

- `parseManifest(text)`: id, name, version, type, schema, description,
  dependencies; any other key is skipped whatever its value; rejects text
  that is not one JSON object.
- `validId(id)`, `splitList(MC2_MOD_DEPS)`.
- `layerOrder(active, depsOf, envDeps)`: the full list of mod folders,
  highest first, with the dependency expansion above, cycle safe.
- `layerable(path)`, `resolve(path, layers, exists)`: the first layer whose
  file exists, with the never-from-a-mod rules.

Tests in `tests/unit/test_mod_layers.cpp`.

## Omnitech as a mod (the test case)

`mods/omnitech/` is made from the whole-folder install `~/gd-mco` and the
stock folder it was made from (`~/gd-base`) by `scripts/make_mod.py`, which
takes every file that differs from the stock folder (never the engine, the
player's files or saves) and writes a `mod.json`. So the mod carries the
local data fixes already in `~/gd-mco` (spelling, string ids, unit superset,
lasko5, Clan Wars 17, Desert Fox voices):

- `data/`: 14431 files, Omnitech's loose tree and the campaigns installed
  over it.
- `art.fst`, `tgl.fst`: Omnitech's.
- `prefs.cfg`: `TerrainTextureRes 256`, `ObjectTextureRes 512`.
- `mc2res.dll`: Omnitech's string table.
- `mod.json`: `"type": "campaign"`.

```
python3 scripts/make_mod.py --base ~/gd-base --installed ~/gd-mco \
    --out <stock game folder>/mods/omnitech --id omnitech \
    --name "MechCommander Omnitech" --version 6.28 --type campaign
```

The same tool should serve MC2X (`~/gd-mc2x`), untested.

Done when, in a copy of a stock game folder with `mods/omnitech/` added and
`-mod omnitech`, the Omnitech main menu comes up (front end at Omnitech's
size), and Clan Wars' first mission and an Omnitech `-mission` run 3000 frames
under `scripts/smoke.sh`, as they do in `~/gd-mco`. The same folder without
`-mod` still plays stock `mc2_01`.

The installed `~/gd-mco` and the Quest's `.mco` package are not changed by
this step; moving them to the mod layout is the user's call afterwards.

## Their data-only mods

`magic-brain-1.45` (`data/missions/corebrain.abx`) and `magic-gamesys-tweaks`
(`data/missions/gamesys.fit`) are magic's MechCommander Omnitech files. The
remaster carries no licence for them beyond its general notices, and
Omnitech's own terms (MCO EULA: non-commercial, keep notices) apply. They are
**not copied into this repo**: they are tested by copying them from the
remaster checkout into a local test game folder only.

Done when each loads as `MC2_ACTIVE_MOD` on stock data and `mc2_01` runs 3000
frames (`gamesys.fit` replaced: the log names the mod layer; `corebrain.abx`
compiles in our ABL).

## Campaigns as mods (step 5)

`scripts/build_campaign.py --as-mod` writes a campaign the way the remaster's
importer (`tools/mc2_import/import_tool.py`) lays out an imported one:
`<game>/mods/<id>/` holding `mod.json` (`"type": "campaign"`, `dependencies`
from the spec's `[campaign]`, such as `omnitech`) and the campaign's own
`data/campaign/<id>.fit` and `data/missions/`. The campaign is then played with
`-mod <id>` (or `MC2_ACTIVE_MOD`) and picked under New Campaign. It is checked
against the layers the game will read: the mod, its dependencies, the game
folder and the source data. Without `--as-mod` the output is unchanged (a
whole game folder). The campaign content itself stays in its own repository.

Checked: Thorin built with `--as-mod` into a copy of a stock folder plays
`th01` and `th03` for 3000 frames with the mod active, and the front-end walk
lists and picks it from the mod (without the mod, it is not listed). The same
walk then stops at pilot ready (its buttons are disabled) both as a mod and
with the files copied into the game folder, so that stop is the walk's or the
campaign's, not the mod layout's. `build_media.py` writing into a mod folder is
not tested yet.

## Not in this step

- The remaster's `.mc2pak` archives, scratch layer, cooked-asset caches,
  merged `models.json`, content digests and the mod picker UI.
- MC2X as a mod: the same mechanism, after Omnitech.

## Verification

- Unit tests: manifest parsing, layer order, dependency expansion, path
  resolution (tests first).
- No active mod: `scripts/check.sh` and the CI smoke (stock unchanged).
- Omnitech and the two Magic mods as above, on desktop GL in WSL.

## Results (2026-12-13, desktop GL, WSL, `~/gd-modtest`)

A copy of `~/gd-base` with `mods/omnitech` made as above (1.4 GB):

- `MC2_ACTIVE_MOD=omnitech scripts/smoke.sh ... --missions "innersphere1
  desfox1 a_0_1" --frames 3000`: all pass. The log shows
  `[mod] load order (lowest to highest priority): base < omnitech` and
  `gos_res: 4281 strings from mc2res.dll`.
- The three front-end walks (`smoke.sh` picks the Omnitech walk when the
  active mod carries Omnitech's layouts): pass, 33, 18 and 12 screens
  (main menu, options, Mechlopedia, new campaign, save and load, purchase,
  mech bay, pilots, a mission, salvage).
- The same folder with no mod: `mc2_01` passes; `innersphere1` stops with
  "Unable to open Mission File", as it should.
- `-mod nosuch`: `[mod] no mods/nosuch/ folder in the game folder`, exit 2.

Their mods, copied from the remaster checkout into the test folder only:

- `magic-gamesys-tweaks`: loads (`gamesys.fit` opened from the mod, checked
  with strace); `mc2_01` and `mc2_03` pass at 3000 frames.
- `magic-brain-1.45`: its `corebrain.abx` is read from the mod, but as a
  plain overlay it stopped the game twice. It calls the ABL function
  `tdebugstring`, which only the remaster registered, and it drops
  `coreAttackTactic`, which every stock warrior brain calls. The remaster
  never mounts it as an active mod: its "Magic Enhanced" AI rule sends the
  stock brain opens to the profile, and its deploy step writes compatibility
  warriors into the profile (`scripts/deploy_payload.py`, `magic_brain_145`).
  Item 16 (PR #230) brings both parts here:
  `tdebugstring` is registered (`code/ablmc2.cpp`), and
  `scripts/magic_brain_compat.py --game <game> --mod <game>/mods/magic-brain-1.45`
  writes the stock warriors from `mission.fst` into the mod with their
  `coreAttack` / `coreAttackTactic` calls rewritten to `magicAttack` (967
  brains, 779 changed). With them it runs as a plain active mod:
  `mc2_01`, `mc2_03` and `mc2_19` pass at 3000 frames, and on the
  `bench/mc2_19.fit` battle Magic's attack order runs (its
  `[MAGIC_ATTACK]` trace fired at 0.2 s, seen through a stderr copy of
  `tdebugstring` in a test build; the committed one prints to the ABL debug
  window only, until the logging facade lands). Without the generated warriors it still
  stops on `coreattacktactic` in `mc2_01_pat1_1.abl`. The AI rule that
  picks the profile without `-mod` is `GAME-RULES.md`.

Not done here: the Android build is compiled by CI only (the resolver is
plain C++ and `stat`); a Quest run with a mod, and Windows (built by CI).
