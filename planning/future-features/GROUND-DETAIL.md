# Ground detail: making the mechs read as big machines

Status: layers (a) and (b) built and merged (2026-12-19: #330 ground
cover, #333 terrain detail, #342 the detail's reach for the tabletop view);
layer (c) waits for gfx-tier2's decals; layer (d) is not scheduled. The
user chose on 2026-12-18, after the mockups (branch `proto/ground-detail`,
not for merging), to build (a) and (b) first, the mid detail at about half
the strength shown. Each layer's "As built" note says where the build
differs from the design below. Still to do on the hardware: the Quest and
Pi costs (`planning/HARDWARE-TESTS.md`, "Ground cover" and "Ground
detail").

## The problem

The user, 2026-12-18: "the lack of ground random detail makes the mechs seem
like small toys. I don't just mean higher resolution textures - this might
need some thought."

The eye judges size from things whose size it already knows. On our ground
it finds almost none:

- The ground is one baked colour map, 25.6 m between vertices, plus one
  greyscale detail texture tiled across the map (or, on a modded map, the
  four-material splat). Seen from the game camera the colour map is smooth
  and the detail texture's repeat is easy to spot.
- Nothing stands on the ground between the buildings and the trees: no
  stones, no grass, no rubble. A 12 m mech on an empty, evenly textured
  plane has nothing to be big *next to*.
- Mechs leave few marks: footprints exist but are faint and short-lived.
- The camera looks down from 112 to 320 m through a narrow 40 degree lens.
  A high, telephoto view of an evenly lit scene with no haze is the look of
  a model railway photographed from above.

So the fix is mostly not resolution. It is objects and marks of a known size,
variation at the scales the eye expects of real ground, and a camera that
does not flatten the scene.

## Scale, measured from the code

| Quantity | Value | Where |
|---|---|---|
| World units per metre | 5 (`worldUnitsPerMeter = 5.01`, `metersPerWorldUnit = 0.2`) | `mclib/terrain.cpp:68` |
| Terrain vertex spacing | 128 units = 25.6 m | `Terrain::worldUnitsPerVertex` |
| Map cell (movement grid) | 128 / 3 units = 8.5 m | `Terrain::worldUnitsPerCell` |
| Maps | 60 to 120 vertices across, 1.5 to 3.1 km | `VR-TABLETOP.md` |
| Mech height | about 12 m (VR pick sphere 30 units = 6 m half height); not measured per model | `VR-TABLETOP.md` |
| Footprint decal | 32 x 32 units = 6.4 m square (`size = 16` is the half width), 16 rotations | `mclib/crater.cpp:188` |
| Crater decal | 64 x 64 units = 12.8 m | same |

### Flat screen

`mclib/camera.cpp`: horizontal field of view 40 degrees (`camera_fov`,
range 20 to 90), tilt 35 degrees by default (20 to 88 from `system.cfg`),
altitude 560 to 1600 units, 1200 by default (112 to 320 m, 240 m by
default). At the default view a pixel of a 1280-wide window covers about
0.14 m of ground at the centre of the screen: a 1 m rock is 7 pixels across,
a 3 m boulder 20, a mech about 80 pixels tall. So stones from about 0.5 m up
are visible in the normal game view. That decides the size table below.

### VR full-size view

- The world is drawn at true geometric scale. `gos_GetVRWorldScale()`
  (`MC2_VR_SCALE`, default 1) multiplies `worldUnitsPerMeter`, and the eye
  poses from `xrLocateViews` (which carry the IPD) are offset by that many
  units per metre (`vr_eye::eyeBasis`, `vr_eye.cpp:103`;
  `gos_xr.cpp` `alignToHead`). A 64 mm IPD is 0.32 units. The stereo
  baseline is right for true scale.
- But the eye is not at human height. It sits at the game camera, 112 to
  320 m up, and head translation is mostly dropped for the followed camera
  (`VR-HEAD-CAMERA.md`). At 112 m a 64 mm baseline gives almost no stereo
  depth (`VR-TABLETOP.md`: "the player hovers 112 to 320 m up").
- So in full-size VR the size of things is read from the same cues as on a
  flat screen: objects of known size, texture density, haze. Stereo does not
  help, and must not be "helped" by widening it: a wider baseline makes the
  world look *smaller* (hyperstereo is the miniature effect).
- Tabletop view (1:600, `table_anchor::kDefaultScale`) is meant to look like
  a model. There a 1 m rock is 1.7 mm; ground cover there is a diorama's
  flock and stones, and only boulders would show.

Answer to the brief's question: **yes, the world is rendered at true
scale, with a true stereo baseline; it reads as small because the viewpoint
is a helicopter's and the ground has nothing of known size on it.**

## What the Vulkan remaster tried

Read in `../mc2-vulkan-remastered` (`docs/VEGETATION-MODULE.md`,
`GameOS/gameos/gos_vegetation.*`, `GameAdapters/vegetation_*.h`,
`shaders/vulkan/terrain/`). The branches `claude/rock-scatter-1` and
`claude/tree-look-9` are not in our clone; what is known of them comes from
that doc. Its licence is GPL-3.0, the same as ours (`license.txt`), so its
code may be ported with credit; its hex tiling is from Mikkelsen's MIT code.

Its owner's verdict on the first attempt (2026-12-07): it did not look like
WARNO or MechWarrior 5. Ground cover was switched off, the scope moved to
"ground rocks first, then maybe grass", and the pebbles that did land were
made off by default on 2026-12-11. The doc's own reading of why:

- far too many shrubs ("still like 10x too many");
- tufty, patchy grass where he wanted an even sward;
- rocks drawn as camera-facing billboards with a ray-cast ellipsoid: they
  read as smooth blobs;
- pebbles first too dark and small, then too prominent;
- no contact shadow at the base of things.

**Take:**

- Placement from a hash of integer cell coordinates and a map seed: no
  random-number state, the same on every machine (`vegetation_clumps.h`
  `mapSeed`, `clumpHash`, `clumpRoll`).
- Exclusions from terrain type, the movement map's cell flags (road, wall,
  gate, impassable), water and slope, with soft fades rather than cut-offs;
  the chamfer `FieldEdge` for ragged edges against roads and shores.
- Rock sizes drawn as min + (max - min) u squared, so most are small;
  boulders with a few satellite stones; more stones on slope breaks; a
  slow cluster field so stones gather.
- `world_patch_noise`: arithmetic-only world noise with a footprint fade
  (an octave fades to its mean once a pixel covers it), and one field
  shared by the ground colour and the cover above it.
- Hex tiling (3 taps) for the mid-scale texture.
- The concrete detail packing (normal, roughness, AO in one texel) and its
  mean-preserving shading, so detail never brightens or darkens the map on
  average.
- Grass bent away from mech feet from a short list of foot positions.

**Avoid:**

- Billboard rocks. Use real low-poly meshes (as `rock-scatter-1` did).
- Its scale of instancing: 10 million instances, three compute passes and
  indirect draws. Not on GLES 3.1 on a Pi, and not needed: CPU-binned
  chunks near the camera are enough.
- Dense shrubs and tufty grass; any default that is prominent.
- Detail normals at up to 9 taps a layer.
- `fract(sin())` hashes: they break at large world coordinates. Integer
  hashes only.

## Layer (a): scattered 3D ground cover

The biggest single cue. Things of known size, in three dimensions, catching
the sun and casting a dark contact edge.

**What:** stones from pebbles (0.12 to 0.35 m) through rocks (0.4 to 1.1 m)
to boulders (1.4 to 3.8 m), rubble near ruins, grass tufts (0.25 to 0.6 m),
small bushes (0.7 to 1.8 m). Sizes are in metres in the data, converted with
`worldUnitsPerMeter`.

**Placement** (pure logic, `mclib/ground_scatter.h` in the prototype, to be
a tested header):

- The map is cut into 3 m cells. Each cell's items come from
  `hash(cellX, cellY, mapSeed, kind)`: no state, no shared generator, the
  same on every machine and every run. The map seed is a hash of the map's
  name (the prototype uses its size).
- Density per kind from the ground class of the terrain type at the cell
  (`land->getTerrainType`, `MC_*_TYPE` in `dmapdata.h`): soft (grass, moss,
  forest floor, tundra, mud) gets tufts and a few stones; hard (dirt, ash)
  gets more stones and few tufts; rocky (mountain, cliff) gets stones and
  boulders. Water, concrete, the cement types, slime and none get nothing.
- Kept off: roads (`GameMap->getRoad`), anything impassable (buildings,
  walls, deep water: `GameMap->getPassable`), water (`land->getWater`),
  and, in the real build, a ragged margin from those (the remaster's
  chamfer distance), slopes over about 50 degrees, and the footprint of
  every building and tree object (the movement map does not mark all of
  them).
- A slow cluster field (8 cells) scales each kind's count, so stones
  gather in patches and leave bare ground between.
- Mods can give a map a recipe in its mission FIT (densities, sizes,
  colours); stock maps use the defaults by terrain type.

**Render-only:** items are never in the movement map, never collide, and
never touch the game's random numbers. Units walk through them. Tufts and
bushes may bend away from a nearby foot in the vertex shader (the remaster's
foot list), which is also render-only.

**Drawing, GL 4.2 and GLES 3.1 alike** (both have instancing, `glDrawElementsInstanced`,
and per-instance attributes with a divisor; `gl_utils.h` already has an
unused instanced helper):

- A handful of meshes, each an instanced draw: three or four rock shapes
  (40 to 80 triangles, generated once at load by jittering a subdivided
  icosahedron, flattened, sunk a quarter into the ground), a tuft (6 to 8
  blades, 12 to 16 triangles, two-sided), a bush (a jittered clump of 60
  triangles).
- Per instance 32 bytes: position (x, y, z), yaw, scale, tint, a fade
  factor, a mesh variant.
- Instances generated per 64 m chunk when the chunk comes into range and
  cached; a ring of chunks around the camera's ground point. No per-frame
  generation.
- Drawn with `eye->worldToClip` times the viewport, the matrix the GPU
  shapes use (`tgl.cpp`), right after the terrain passes in
  `MC_TextureManager::renderLists`, depth test and write on. In VR the
  draw runs once per eye with that eye's matrix.
- Lit by the terrain's sun (`eye->lightDirection`) and ambient, tinted from
  the colour map under the instance (one texture read in the vertex
  shader: stones take the ground's colour, desaturated and darker, so they
  belong to it), with a contact darkening toward the base.
- Fade by screen size, not distance: each instance shrinks into the ground
  over the last pixels of its reach (so nothing pops), and kinds have their
  own reach. The far reach for boulders is the clip distance; pebbles stop
  at about 60 m.

**Cost:**

| Platform | Budget | Estimate |
|---|---|---|
| PC | 20k instances, all kinds | under 0.3 ms GPU; generation per chunk well under 1 ms |
| Quest 2, full-size VR | 4k to 6k instances, 40-triangle rocks, tufts within 40 m; drawn twice (once per eye) | about 250k triangles per frame both eyes, 0.5 to 1 ms of the 11 to 13.9 ms frame; the tile GPU's binning cost grows with triangles, so the triangle budget, not the shading, is the limit |
| Quest 2, tabletop | boulders and rocks only | negligible |
| Pi 4 | 1k to 1.5k instances, stones only, 20-triangle meshes, no tufts | about 1 to 1.5 ms of a 33 ms frame; VideoCore VI is vertex-bound |

The CPU-projected prototype is not the design: it draws every triangle
through the 2001 screen-space path, fine for judging the look under
llvmpipe and nothing else.

**Art:** procedural. Rock meshes generated at load from a seed; tuft and
bush meshes generated; colours from the colour map. No new art files, no
licence question. Optional later: a few CC0 rock scans (Poly Haven) baked
down to 80 triangles, for a mod.

**Options** (as built): one option, `GroundCover` (More Options, "Ground
cover"): Off, Low, High; High on the desktop, Low on GLES (the Pi and the
Quest). The separate rocks, cover and density options of the first design
were folded into it: Low has shorter reaches and 0.6 times the items.

**As built** (#330, `mclib/ground_scatter.h`, `mclib/groundcover.cpp`,
`shaders/gos_ground_cover.*`):

- Five kinds: pebble, rock, boulder, tuft, bush. Reaches in metres at High
  60, 160, 300, 90, 250; at Low 35, 90, 180, 50, 140.
- Placement per 3 m cell from a hash of the cell and the map's name, in
  blocks of 8 x 8 cells, kept in two layers by reach (pebbles and tufts;
  the rest) so the short-reach kinds are gathered over a small area only.
  Gathered again after the camera's ground point moves 4 m, not per chunk
  of 64 m.
- Drawn instanced (`gos_RenderIndexedArrayInstanced`), lit through the
  terrain's lights as the mechs are, fogged, after the terrain passes.
- The prototype's development gate (`MC2_GROUND_DETAIL`) is gone.

## Layer (b): detail at several scales in the terrain shader

**Where it plugs in:** the terrain's second pass. `quad.cpp` already queues
every non-cement triangle a second time, for the map's detail texture
(`reserveDetail`) or, on a modded map, for the splat (`drawSplat`), and
`txmmgr.cpp` draws that pass with `gos_Alpha_Modulate2X` over the colour
map. Layer (b) replaces the stock detail texture's shader with
`gos_ground_detail`, which gets the place on the map as u, v (as the splat
does), so world position is known in the fragment shader. No extra
geometry, no extra pass. The colour-map pass, and the baked shadows and AO
`gfx-tier2` is adding to it (`GRAPHICS-TERRAIN.md`), are untouched. On a
splat map the same three scales go into `gos_terrain_splat.frag`.

All three output around 0.5 grey, so Modulate 2x keeps the colour map's
colour and baked light, and they average to no change at a distance.

1. **Macro variation** over 70 to 300 m: brightness plus or minus about
   15 percent and a slight warm or cool shift, from world-space noise. It
   breaks up the even look of the colour map over the distances a mech
   walks in a minute. Prototype: three octaves of value noise, computed.
   Real build: one tap of a 256 x 256 tiling noise texture (two taps,
   rotated, for no visible repeat), which is cheaper than the arithmetic on
   the Quest and the Pi.
2. **Mid-scale detail:** the map's own detail texture (stock data, no new
   art) with hex tiling (Mikkelsen, the remaster's `terrain_hex_tiling`):
   3 taps, every copy shifted and turned, so no grid shows. A second copy
   at 0.23 times the scale gives the 30 to 50 m blotches the stock detail
   lacks. Normalised by the texture's own average (its smallest mip), so
   it never changes the map's brightness.
3. **Near-camera detail normal:** relief at 0.4 to 1.5 m (clods, small
   stones pressed in), lit against the sun and fading in only where a
   pixel covers less than about 0.3 m, so it costs nothing far away. Low
   sun shows it most. Prototype: computed height noise and finite
   differences. Real build: one tap of a tiling normal map, packed like
   the remaster's concrete detail (normal xy, AO), shaded with its
   mean-preserving term so it never darkens the ground on average.

**Cost:**

| Platform | What runs | Estimate |
|---|---|---|
| PC | all three, computed | negligible |
| Quest 2 | macro 2 taps, hex 3 taps, normal 1 tap near only; about 7 taps and 40 ALU in a pass already drawn | 0.5 to 1 ms at full eye resolution; the pass already exists, so no new bandwidth for geometry. Hex tiling's 3 taps are the most expensive part: on the Quest it may run on the near half of the screen only |
| Pi 4 | macro 1 tap, plain detail 1 tap, no normal | about the cost of the stock detail pass, which it replaces |

**Art:** procedural noise; the map's stock detail texture; for the normal
map, one generated tiling texture (or a CC0 one from Poly Haven, as the
remaster used `aerial_grass_rock`).

**Options** (as built): `GroundDetail` (More Options, "Ground detail"):
Stock (the original detail texture), Low (macro and one hex-tiled copy),
High (two copies and the relief); High on the desktop, Stock on GLES until
the pass's cost is measured on the Pi and the Quest. `GroundDetailReach`
("Ground detail reach"): Near, Far, Farthest scale the pixel size the
relief fades by (1, 2.5, 5 times), for the headset's tabletop view, where
the whole map is small; Near by default.

**As built** (#333, #342, `mclib/quad.cpp` `detailRoute`,
`MC_TextureManager::renderGroundDetail`, `shaders/gos_ground_detail.*`):

- Noise from one generated 256 x 256 texture (`mclib/ground_noise.h`,
  tested): macro, medium, hue and relief channels, not computed noise.
- The relief is computed from that texture's relief channel by finite
  differences, not a normal map; full under 8 cm a pixel, gone by 35 cm,
  times the reach.
- Not yet on splat maps: there the splat keeps the pass, as before.
- The pass replaces the stock detail texture's pass; it adds none. Its
  multitexture mode is 9 (`gos_Multitexture_GroundDetail`; tier 2's
  ground term took 8).
- Cost under llvmpipe, mc2_01, median frame: about 21 ms Stock, 56 to
  64 ms Low, 86 ms High, with the ground term on; a desktop GPU does not
  notice it, the Quest and the Pi are not measured.

## Layer (c): marks mechs leave

**What exists:** `CraterManager` (`mclib/crater.cpp`) is a 2001 decal list:
1000 entries in a ring, footprints (32 x 32 units, an atlas of mech feet in
`feet`, 16 rotations) and craters (64 x 64 units). Footprints are placed
at each gesture's foot-down frames in `Mech3DAppearance` (`mech3d.cpp`
around line 3150, `addCrater(rightFootprintType, ...)`), only for visible
mechs with non-weapon effects on (`useNonWeaponEffects`). The ring
overwrites the oldest entry, so in a busy battle prints vanish within
seconds, and they are drawn flat with the alpha of the atlas only.
(`Mech3DAppearance::updateFootprints` is an empty leftover.)

Weapon craters there use `RandomNumber`, the game's shared generator
(`weaponbolt.cpp`, `mech.cpp`): already in the deterministic baseline, so
not ours to change, but nothing new may do the same.

**What to add**, on the decal system `gfx-tier2` is adding for impacts:

- Footprints as decals with depth: darker in the middle, a lighter rim of
  pushed-up soil, lit by the detail normal's sun term so they show relief
  at low sun. Size from the mech's tonnage, not one size.
- Lifetime by distance from the camera and age, not by a shared ring:
  prints near the camera last minutes and fade.
- Tracks for tracked vehicles and ruts for wheeled ones: a strip decal laid
  along the path every few metres (new; the 2001 code has none).
- Trampled cover: tufts under a foot flatten (the remaster's foot list) and
  stones inside a print are not drawn.
- Rotation and placement from the mover's own state, never a random
  number; still render-only.

**Cost:** one more decal type in the tier-2 system; a few hundred decals in
range at most. On the Quest each is a small screen-space quad or a
projected box: under 0.3 ms. On the Pi, the stock footprints only.

**Art:** the stock `feet` atlas (stock asset), plus a generated track and
rut strip.

**Options:** the remaster has none for footprints. `GroundMarks`: off,
stock (2001 prints), full.

## Layer (d): view and scale cues

- **Flat screen:** the 40 degree lens from 240 m is the model-railway
  view. A wider lens from lower down keeps the same ground in view but
  puts more of it at a glancing angle and gives perspective depth. The
  mockup uses `-benchfov 55` at a lower altitude. Option `CameraFov`,
  default unchanged until the user judges.
- **Aerial perspective:** a little height and distance haze (gfx-tier2's
  valley fog) is a strong size cue: things far away should be lower in
  contrast. Not new work here, only a request to tier 2 that its haze
  starts within the normal view distance.
- **VR full-size:** keep the true IPD. Offer a lower "ground view" altitude
  (down to 10 to 30 m, behind a mech's shoulder) as an option for the
  full-size view, where stereo and the head's own movement both start to
  work: the cover of layer (a) is what makes that view worth having.
  Separate feature, its own spec if the user wants it.
- **Known objects:** trees and buildings in the stock data have not been
  measured against the 12 m mech; if trees are small, the mechs look like
  toys next to them for a different reason. A measurement pass belongs to
  the first build step.

## Interface with gfx-tier2 (agreed 2026-12-18)

`gfx-tier2` owns `GRAPHICS-TERRAIN.md` (PR #320) and the ground bake
(PR #328). Agreed with that session:

- **Passes.** Tier 2 owns the colour-map pass (material `gos_terrain`,
  `gos_Multitexture_GroundTerm`). This work owns the second pass (detail or
  splat, `gos_ground_detail` / `gos_terrain_splat`). The splat material
  keeps priority. Tier 2 drops its stub `ground_detail()` hook, since the
  detail lives in this pass.
- **Sun.** A uniform `sun_dir` (world space: x east, y north, z up, pointing
  to the sun), from tier 2's `groundbake::sunDirection()` in
  `code/groundbake.h` (`std::optional<glm::vec3>`, unit; `nullopt` at night
  or with the sun under 0.05 z, when the relief term is off). Not yet
  done: the build still lights the relief by `eye->lightDirection`, the
  light the bake takes its sun from.
- **Shadow damping.** The detail normal's relief term is multiplied by
  `mix(1, R, ground_params.z)`, where R is the red channel of tier 2's
  ground term (RGBA8 in map UV: R object-shadow light 1 to 0.4, G AO,
  B relief, A water depth) and z the Shadows option. The texture and its
  `ground_map` numbers come from `mclib/ground_term.h`
  (`mc2::ground_term::state()`: texture, west, north, side), bound as a
  second sampler in this pass. Tier 2 writes its uniforms into the
  `gos_terrain` variants only, so this pass sets its own `ground_map` and
  `ground_params` copies; the Shadows weight is `useShadows`
  (`mclib/msl.cpp`). This pass already has map UV, so it needs no
  unprojection. Not yet done.
- **Decals.** Tier 2's decal PR (its step 4) takes world x, y, a yaw, a size
  in world units, an atlas cell and a lifetime or fade, with a cap that
  recycles the oldest; render-only, no shared random numbers. One atlas,
  with a row reserved for footprints (mech foot, tracked, wheel). Layer (c)
  waits for it.
- **Noise.** `shaders/include/noise.hglsl` (integer hashes, value noise) is
  shared; tier 2's fog and shoreline use it too.

## Order of work, if all are chosen

1. Done (#330): `ground_scatter.h` with unit tests, then instanced cover
   on GL and GLES. Still to do: the Quest budget run.
2. Done (#333, #342): `gos_ground_detail` with texture-based noise, for
   colour-map maps. Still to do: splat maps, tier 2's sun and shadow
   damping, the hardware cost.
3. Footprints and tracks on the tier-2 decal system.
4. Camera options after the user's verdict on the mockups.

Each step keeps the `-deterministic` checksums (mc2_01 `b0a33e94`, mc2_19
`ee06cdba` at 3000 frames): no step reads or writes game state or the
shared random numbers.

## Mockups

On `proto/ground-detail` (commit `0f6ed53e`), gated by `MC2_GROUND_DETAIL`
(a bit mask, default off): 1 macro, 2 hex detail, 4 detail normal, 8 cover,
16 footprints drawn twice as dark (a stand-in for layer c). Shots from
`bench/ground_<map>[_fov55]_<camera>.fit` (one camera position each: the
bench director's framing offset carries over between segments and is capped
at twice the altitude) under llvmpipe with `-bench`, `MC2_FREE_CAMERA` and
`MC2_DRAW_ALL`, at 1280x800 with detail textures, shadows and non-weapon
effects on. Maps: mc2_01 (island grassland) and mc2_09 (dry rocky valley).
The wide-lens shots add `-benchfov 55` at 0.7 times the altitude.

Render-only, checked: every variant left the bench state hash unchanged on
both maps (mc2_01 `9947ea6c`, mc2_09 `8e873c78`), and `-deterministic` at
3000 frames with every layer on gives mc2_01 `b0a33e94` and mc2_19
`ee06cdba`, the baselines.

Notes from building it:

- The 2001 path draws pre-projected vertices through a dynamic mesh of
  10,240 vertices; larger batches are dropped without an error. The real
  ground cover uses its own vertex buffers and instancing, so this is a
  prototype trap only.
- `Terrain::getTerrainType` is declared but not defined; the movement map's
  cell terrain (`GameMap->getTerrain`) is the per-cell terrain type to use.
- Even sprinkling looked fake at once; patches from a smooth field with
  bare ground between read better (the remaster's lesson, confirmed).
- The hex-tiled mid detail is grainy on mc2_09 at the strength shown; about
  half is likely right.

The contact sheet was sent to the user, who chose layers (a) and (b)
(see Status).
