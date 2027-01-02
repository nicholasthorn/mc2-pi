# Importing MechWarrior 4: Mercenaries campaigns

Written 2026-12-28 as a feasibility study. Status: **study only. Nothing is
built, and nothing could be tried: there is no MechWarrior 4 install on the
development machine.**

## In short

- **Can we: yes**, for MechWarrior 4: Mercenaries, from a copy the player
  owns. The Vulkan remaster (`ThranduilsRing/mc2-vulkan-remastered`) ships a
  working converter in its 0.2.1 release, so the route is known.
- **How much: more than the MechCommander 1 import** (`MC1-IMPORT.md`). MW4's
  terrain is a mesh, its archives are a new format, and its missions were
  written for one pilot in a cockpit.
- **The mission scripts are the lucky part.** MW4 scripts are written in ABL,
  the language this engine runs. They are rewritten, not reinvented.
- **Recommended shape:** run on the Omnitech mod, with Omnitech's own chassis
  standing in for MW4's mechs. That avoids the one large engine feature we
  lack (skinned glTF mechs as new chassis).
- MW4's data is copyrighted. A converter reads the player's own install, its
  output stays on that machine, and neither goes in this repository or a
  release.

What was verified by reading or by a check here is marked **(checked)**. The
rest is what the remaster's converter and notes say; none of it was run.

## What the remaster has

- **A finished converter, not a plan (checked).** `modkit/tools/mw4_convert`
  in the 0.2.1 update: 33 Python files, about 12,500 lines, started from the
  game's Mods window or a batch file.
- **It is not in their public repository (checked).** Their
  `scripts/release_modkit_tools.txt` says the campaign converters live in a
  separate tools repository and pins a commit of it. The public branch
  `claude/mw4-port` holds the first week's version only (terrain, one mech,
  a stock fight). The plan documents the code cites are not public either.
- **Young.** Their branches run from 2026-12-21 to 2026-12-27. The 0.2.1
  notes say not every mission was played to its end.
- **Licence.** The converter files carry no licence marking; their
  `LICENSES.md` calls remaster code MIT "where marked". It is a reference
  for formats and method here. No code is copied from it.

### Coverage (their claims)

- Mercenaries only. Vengeance and Black Knight are not mentioned.
- 39 field contracts over three routes, each route with its ending film,
  and 16 Solaris arena matches.
- Reads `RESOURCE/core.mw4`, `props.mw4`, `textures.mw4` and the mission
  archives. About 12 GB of work space, 20 to 60 minutes.
- Archive entries marked as encrypted are reported and never decoded. That
  costs a few mechs, and all of MW4's own weapon loadouts.

### How a contract becomes a mission (read in the code)

| Part | Method |
|---|---|
| Archives | A reader for the VBD container (LZW entries) and for ERF meshes; every size and offset treated as untrusted |
| Terrain | The mesh is rasterised onto MC2's height grid: vertices 128 world units apart, 5.01 world units per metre, the grid a multiple of 20 vertices. Top surface wins |
| Movement | Cells closed where the slope passes the editor's 45 degree cliff rule, under buildings, and in water |
| Ground look | Colour map and terrain types from MW4's baked ground images and material grids |
| Units | The mission archive's records give mechs, vehicles, turrets, buildings, nav points, sides, positions and facing; the drop zone file gives the player's lance |
| Objectives | Texts from the objective records. Each becomes an objective the engine leaves open until the script resolves it |
| Mission script | Rewritten ABL over a layer of 200 MW4 calls: 84 implemented, 97 that do nothing on purpose (cameras, music, HUD, ratings), 19 listed as gaps |
| Enemy AI | Each unit's own MW4 script becomes a brain file, each state a function. Turrets keep the engine's fire control |
| Mechs | The MW4 mesh on a borrowed stock skeleton and its clips, as a skinned GLB chassis from a mod |
| Loadouts | Not MW4's. From stock, Omnitech or MC2X where the mech exists there, else the primary configuration Sarna lists, in the nearest MC2 weapons |
| Vehicles, turrets, buildings | GLB models as new object types. Aircraft and boats are ground stand-ins. Their first version used a table of stock stand-ins instead |
| Economy | MW4's contract tree, its black market deliveries by week, the start company and its pilots. Pay divided by 100 |
| Sound, film | Voice and music files copied unchanged and played by name; the ending film of each route |
| Screens | MW4's between-mission pages rebuilt from the player's art, drawn by their engine's mod page system |

Left out by them: cinematics, faction ratings, battle armour, special
munitions, salvage chances, flying aircraft, floating boats.

## What their engine has that ours lacks (checked against `pi-port`)

- **Skinned GLB mechs as new chassis** (`package_chassis` there). We have
  nothing like it: our glTF support is static, render-only props
  (`KTX2-GLTF.md`).
- **Script functions.** Of the functions their script layer calls, we lack
  `fieldpointvisible`, `findgroupcontact`, `getgroupmode`, `setgroupmode`,
  `setfieldfocus`, `setunitsensorvisible` and five MW4-specific ones (find a
  target, face a target, last attacker, strikes, an event hook). Everything
  else it calls is registered here. Their main has 41 functions we do not;
  most are not used by the MW4 layer.
- **Objectives resolved by script.** `Mission::setObjectiveStatus` here is
  still the stock one, which writes to the old objective array and not to
  the objectives the game shows. They added a bridge.
- **Campaign extras:** pages a mod brings for the screens between missions,
  and saved damage, wounds and shop stock. We have neither.
- **Not needed here:** their pilot mode and its MW4-style display.

We already have what else it leans on: mod folders with `mod.json`
(`MOD-FORMAT.md`), sound by file name, MPEG films, static glTF props.

## What the player needs

- A full install of MechWarrior 4: Mercenaries. **None was found on the
  development machine (checked** in the usual game, program and download
  folders and the Microsoft Games registry key; not a whole-disk search).
- The formats involved: VBD archives (`*.mw4`), ERF meshes, fixed-size
  binary records for missions, ABL text for scripts, WAV, MPEG.

## Against the MC1 import

Reusable from the MC1 tools (private repository, `tools/mc1-import`):

- the terrain packet writer that takes any height, and the move-data rebuild
  in the spike engine;
- `scripts/build_mission.py`, `scripts/build_campaign.py` and the validators;
- the ABL script and brain rewriters, as a method and partly as code;
- the Omnitech variant mapping and the purchase list writer;
- the briefing and voice pipeline;
- the smoke harness.

New work:

- the VBD and ERF readers;
- mesh to height grid, and ground colour from baked images;
- the mission record reader;
- the MW4 script layer (the bulk of it);
- the contract tree, shop and pilot readers.

**Which mod: Omnitech.** It has most of the MW4 roster already (the
remaster takes many loadouts from it), Clan and Inner Sphere weapons, and
our MC1 campaign runs on it. Stock lacks too many chassis. Omnitech cannot
be redistributed, and neither can converted MW4 content, so nothing is lost.

## Recommendation

Worth doing if the aim is MW4: Mercenaries as a campaign where the player
commands a lance. It will not feel like piloting. Do it the cheap way first:

1. **Proof:** read one map from an install (the remaster began with a small
   arena map), write it through the MC1 map writer with Omnitech units, and
   run it 1500 frames headless with `scripts/smoke.sh`.
2. One contract: its units as Omnitech chassis and stock stand-ins, its nav
   points, objectives written by hand.
3. The script layer, with the missing script functions and the objective
   fix as engine PRs here (they are general, and hold nothing of MW4).
4. The opening route of contracts as a campaign; then the shop, pilots and
   voices; then the remaining contracts. Arenas last, if at all.

Step 1 needs an install. Before one exists, only readers against synthetic
files can be written.

### Risks

- **Map size.** Not known without an install. This engine is proven at 120
  vertices a side, and at 180 by the MC1 work. Larger maps are untried, on
  the Quest above all.
- **Fit.** Missions built around one pilot and scripted lancemates may be
  too easy or too odd under RTS control. The remaster has pilot mode to
  fall back on; we do not.
- **Stand-ins.** Aircraft, boats and dropships have no equivalent here.
- **Scripts.** 19 calls are gaps even for the remaster, and its missions are
  not all played through.
- **Encrypted data.** Some mechs and all original loadouts cannot be read.

## Open questions (the user's)

- Getting a copy of MW4: Mercenaries onto the machine.
- Omnitech stand-ins for the mechs, or MW4's own models (which needs skinned
  glTF chassis in the engine first).
- First scope: the shortest route, or all 39 contracts.
- Where the converter lives. Suggested: the private campaigns repository,
  like MC1's, with only general engine changes and this document here.

## Affected areas

Engine and game (script functions, script-resolved objectives), data tools
(the converter, outside this repository). Renderer, platform layer, shaders
and build: untouched, unless MW4's own models are wanted.
