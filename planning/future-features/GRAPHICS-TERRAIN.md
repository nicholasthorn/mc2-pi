# Ground, water and sky: baked shadows and AO, decals, shoreline, sky, valley fog

Status: built, all five items (#328, #332, #334, #335, #338, landed
2026-12-19); hardware checks not run. Spec of 2026-12-18. Graphics group 2 of the remaster
alignment (`REMASTER-ALIGNMENT.md`); group 1 (anisotropic filtering, gamma,
weapon VFX) is a separate spec and branch, and writes the shared options table.

## Problem

The Vulkan remaster has five medium-sized looks that our GL 4.2 and GLES 3.1
renderers lack: ground shadows and ambient occlusion baked per map, weapon
impact decals, foam where water meets land, a sky behind everything, and fog
banks in valleys. Ours draws the 2001 pipeline: a pre-lit colour map, per-frame
projected shadows for every building and tree, a sky ring with nothing above it
(a camera turned upward, in VR or a staged cutscene, sees black), water with an
alpha edge, and a height fog with no shape.

The remaster builds these with compute, ray tracing and full-screen passes. The
Quest 2 (a tile GPU, stereo at 72 to 90 Hz) and the Pi 4 cannot pay for extra
full-screen passes, so each look is rebuilt here for that budget: work done once
per map on the CPU, and at most a texture fetch or a few instructions in a
shader we already run.

## What the remaster does

Read from `../mc2-vulkan-remastered` at `043494543`; option names and ranges from
`Gates/render_options.h`.

| Item | Option | Remaster |
|---|---|---|
| Ground AO | `GroundAo` bool, on | CPU, once per mission, one texel per 128 wu vertex: 8 directions, horizon up to 16 cells; ambient only. Terrain shape only. |
| Sun shadows | (no player key; `ShadowQuality`) | GPU bake to a 1-2 wu mask of the terrain: props, buildings and trees rasterised in light space, soft edges (sun 1.5 deg), terrain self-shadow; dirty tiles re-baked when a building falls. Receivers floor at 0.4. |
| Impact decals | `ImpactDecals` 0-2, 2 | Procedural scorch and crater art; per-class size and life (laser 4.5 wu, 50 s; missile 15-22 wu, 90 s; artillery 40-80 wu, 120 s); full for 70% of life then fades; 96 (level 1, no unit scars) or 256 (level 2); least life left is evicted. Variation from a hash, not the game's RNG. |
| Shoreline | `ShorelineLook` 0-2, 1 | Per pixel water depth over its gradient as distance to shore; foam line, wet band on the land side, lagoon tint; level 2 is FFT waves (ours: foam bands, shading only). |
| Sky | `SkyWeather` bool, off | Off is an HDRI sky (ambientCG `DaySkyHDRI063B`, CC0, in their repo), chosen by the mission's sky number; on adds atmosphere, volumetric cloud shadows and weather. |
| Valley fog | `ValleyFog` 0-2, 2 | Full-screen pass, 6 or 10 samples, over a "fog floor" (the lowest ground within 1024 wu, smoothed). Only mc2_03 has it: thickness 220 wu, colour (0.86, 0.90, 0.98). |

## What ours already has

- **Colour-map light.** Stock maps ship `.burnin` colour maps: the 2001 editor
  burnt its light and relief shadows into them (`TerrainColorMap::burnInShadows`,
  editor only). Their quads are drawn white. Cement pads without an overlay are
  tiling textures lit per vertex (`TerrainQuad` light, with the editor's per-vertex
  shadow bit), and roads and other overlays are tiling textures drawn on top.
- **Object shadows.** Every building, tree and unit draws a projected shadow each
  frame (`useShadows`, `ObjectManager::renderShadows`).
- **Craters and footprints.** `CraterManager`: up to 1000 quads on the ground, a
  crater for each shot that misses onto land. Their rotation comes from the game's
  `RandomNumber`, so they stay as they are.
- **Height fog.** `calc_fog_factor` (`shaders/include/scene.hglsl`) and the CPU
  copies fog everything below the mission's `FogStart` elevation.
- **Sky.** `theSky`: a 16-vertex ring, about 260 wu below to 506 wu above the
  camera, at 984 wu, with two textures per sky number (`sky01_front_right`, ...).
- **Water.** Per-vertex alpha by depth (`alphaEdge`, `alphaMiddle`, `alphaDeep`)
  and two scrolling textures.

## Approach

### The shared piece: world position in the terrain and water shaders

Terrain and water reach the GPU already projected (`gos_VERTEX`: screen x, y, z,
rhw). `Camera::projectZWith` is affine in homogeneous coordinates, so one 4x4
matrix `S` maps a world point to `(x, y, z, 1) / rhw`, and its inverse gives the
world point back in the vertex shader; it is linear, so the varying interpolates
correctly. `S` is set per frame, and per eye in VR, from the camera that projected
the vertices. (`TERRAIN_DEPTH_FUDGE` moves z by a hair; the error is well under
a texel.)

A new material, `gos_terrain` (a variant of `gos_tex_vertex`), is chosen for the
terrain lists in `MC_TextureManager::renderLists` (`MC2_ISTERRAIN`) and for water.
With world position it has map UVs for every terrain pass: colour map, cement
pads, overlays and the detail pass. It samples one map-wide texture, the
**ground term**, and keeps everything else as `gos_tex_vertex` does. With every
option off it is `gos_tex_vertex` plus a constant; the old material stays for
everything else.

Ground term texture: RGBA8, map-wide, about 8 wu per texel (a stock map of
120 x 128 wu is 1920 texels; capped at 2048, filtered, no mips needed past 4):

| Channel | Meaning |
|---|---|
| R | object sun visibility (buildings, trees), already turned into a light multiplier |
| G | ambient occlusion multiplier |
| B | relief sun visibility (terrain self-shadow), as a multiplier; 1 on stock maps (below) |
| A | water: signed depth below the water plane, for shoreline foam and the wet band |

A second small texture, the **ground field** (R8, 128 wu per texel, the height
grid's size), holds the valley-fog floor.

**Room for procedural ground detail.** Agreed with the ground-detail work
(`GROUND-DETAIL.md`, 2026-12-18): it owns the terrain's second pass (the
detail / splat pass, `gos_Alpha_Modulate2X`), this work owns the colour-map
pass and what is baked into it. That pass can bind the ground term as a
second sampler and read it by map UV (`ground_map`, `mclib/ground_term.h`),
to damp its detail lighting in shadow. Shaders share noise through
`shaders/include/noise.hglsl`, and its footprints are decals of item 2, with a
reserved row of the atlas.

### 1. Baked sun shadows and ground AO (`GroundAo`)

One bake per mission, on the CPU, on the mission's first gameplay frame (every
object is placed by then), on the main thread; a worker thread only if the Pi
time calls for it.

- **Light.** The mission's own: `eye->lightDirection`, sun and ambient colours.
  `SunAxisFix` and `SunElevationFix` are not touched.
- **Relief shadows.** Stock maps already have them: the colour maps hold the
  editor's relief shadows, and cement pads and overlays take the editor's
  per-vertex shadow bit (`calcLight`). So on stock maps B is 1 and its weight
  0 everywhere; PR 2 builds the tracer (march from each texel toward the sun
  over the height grid, soft edge from the angle by which the ray clears the
  horizon, unit-tested) but does not run it. A map whose FIT says its colour
  map is unlit (`[Terrain] ColorMapUnlit=1`, for mods) is where it would be
  turned on, later.
- **Object shadows.** Each building's and tree's shadow shape (the shape the
  runtime shadow uses: its own shadow shape, or LOD 0) in its rest pose,
  placed and turned as drawn, is projected along the runtime shadows' own
  light direction (the world's infinite light, as `MultiTransformShadows`
  does) onto the plane at the object's base elevation and rasterised into a
  coverage mask, at 4 x 4 points a texel: a tree's needles are thinner than
  a texel, so a texel takes the square root of the share of its points they
  cover (a quarter covered reads half dark, close to how the runtime's crisp
  shadow looks from the game camera). Trees use a softer coverage (0.8) for
  their gaps. A 3 x 3 tent blur gives the penumbra. Only with a still sun: a
  mission whose day cycle is shorter than 100000 s (`DayToNightTime`; stock,
  only mc2_demo at 500 s) keeps its runtime object shadows, which follow the
  sun, and bakes AO alone. Likewise if the `gos_terrain` material failed to
  load: then nothing is baked. Long shadows fade as the remaster's do
  (1 - 0.65 over 0 to 480 wu). Left to the runtime shadows: objects drawn
  with a mod's model, spinning buildings, and anything already damaged.
- **From visibility to a multiplier.** The colour map already has sun light
  in it, so shade is the ambient share of the texel's light:
  `ambient / (ambient + sun * max(N.L, 0))`, from the height-grid normal and
  the mission light, floored at 0.4 as in the remaster. R = `mix(shade, 1, visibility)`.
- **AO.** The remaster's terrain-shape AO (8 directions, steps of 1 to 16
  cells, the same falloff), at 128 wu and upsampled, times building-base AO:
  a falloff ring outside each building's footprint (width 0.3 times its
  height, at most 24 wu, strength 0.35); none for trees or forest clumps.
  Ambient only: G is applied to the ambient share as the remaster does.
- **Runtime.** With the bake on, static objects in the bake draw no projected
  shadow (`renderShadows` skips them), units keep theirs: on the Quest and Pi
  this saves work rather than adding it. A destroyed or felled object is
  noticed by a cheap scan of the baked set (a few hundred flags, every 8
  frames), and the rectangle its shadow and AO covered is baked again without
  it and sent with `glTexSubImage2D`.
- **Time and cache.** Measured on WSL (x64) for mc2_01, mc2_03, mc2_17,
  mc2_19, and an estimate for the Pi 4 (Cortex-A72, about 5 to 8 times
  slower single-threaded than this machine). Target under 0.5 s on desktop.
  Measured in PR 2 on a loaded WSL: 310 to 700 ms (mc2_01 about 340, mc2_03
  about 400, mc2_17 about 600, mc2_19 about 360), so a Pi estimate of 2 to
  5 s. Over the 2 s line: the cache or a worker thread is the next step,
  after a person times it on the Pi (`HARDWARE-TESTS.md`).
  If a stock map takes over 2 s on the Pi estimate, the result is cached in
  the user data directory (`<user dir>/cache/ground/<mission>.<hash>.bin`, the
  hash over the height grid, the object list, the light and the bake version),
  never in the game folder.

### 2. Impact decals (`ImpactDecals` 0-2)

Built (PR 6): the pool, the table and the art in `mclib/impact_decals.{h,cpp}`
(unit-tested), the hooks and the drawing in `code/impactdecals.cpp`. As built:
the weapon hook is the bolt's miss on land (`WeaponBolt::update`, where the
stock crater goes; a hit on a unit marks nothing), the class from the weapon's
ammo type and whether its bolt is a beam; explosions with a damage radius
within 30 wu of the ground mark as a missile scorch below 20 wu of radius and
as a blast above. The hash takes the position and a count of decals, not the
frame. The atlas has ten cells (five classes, two variants each) and a clear
last row for footprints. The scorch is alpha-blended darkening in the crater
state (`AlphaInvAlpha`, the ground term applied), lit and fogged by the
craters' own function (`craterLightAndFog`, moved out of their loop). The
clock is the mission's (`scenarioTime`), so marks hold while paused. Marks
over 60 wu are cut 5 x 5, not 3 x 3, so a blast follows rolling ground. The
original plan:

- Render-only ring of decals, separate from `CraterManager`: 96 at level 1,
  256 at level 2. A new decal takes a free slot or evicts the one with the
  least life left; a hit within half a radius of a decal of the same class
  refreshes and grows it (to 1.6 times) instead.
- Events: a weapon's impact on the ground (hit or miss; not water) and
  explosions (`createExplosion`: deaths, mines, artillery). The hook copies
  position, weapon class and damage, and calls nothing in gameplay. Rotation
  and variant come from a hash of position and frame number, never
  `RandomNumber`, so `-deterministic` checksums cannot move.
- Sizes and lives: the remaster's table (laser 4.5 wu long and thin, 50 s;
  ballistic 9 wu, 45 s; PPC 14 wu, 60 s; missile 15 to 22 wu, 90 s; artillery
  40 to 80 wu, 120 s). Full for 70% of the life, then fades. No unit scars.
- Art: our own, generated at load on the CPU (a 256 x 256 atlas of six
  scorch and blast shapes from value noise), so nothing to license.
- Drawing: like craters, quads laid on the terrain, subdivided 3 x 3 above
  20 wu so they follow the ground, in the crater list (alpha, depth test, no
  depth write). Multiplicative darkening with a faint glow while hot, through
  the existing crater state. No new pass.

### 3. Shoreline (`ShorelineLook` 0-2)

Built (PR 5): `shaders/include/shoreline.hglsl`, called from `gos_terrain`
for the water and the land beside and under it, which draw with the ground
term already; `ShorelineLook` and the time reach it in the ground term's
spare uniform slots. It needs the bake, so `GroundAo` off leaves stock water.
Two findings from building it: the stock water is nearly clear (AlphaShallow)
down to the mission's `AlphaDepth`, so the shore a player sees is there, not
at the water plane, and the bake now stores the depth below that edge; and on
wide shallow flats the depth stays small far from the shore, so the foam goes
by distance (the depth over its screen-space slope), not by depth. The ground
term is now always sampled bilinear, whatever filter the draw sets for its
own texture (a smooth field read at the draw's filter could come out stepped).

From the ground term's A channel (signed depth), in `gos_terrain` for water and land:

- **0 Current:** stock water, nothing added.
- **1 FoamFirst:** water side: a foam line where depth is 0 to 6 wu, broken by
  two scrolling value-noise octaves on world position, colour (0.72, 0.80,
  0.78), and a lagoon tint over the first 24 wu of depth. Land side: a wet
  band, darker and warmer, up to 16 wu above the water line.
- **2 RealWaves:** level 1 plus foam bands that run toward the shore
  (`sin(distance * k - time)`, masked by noise). Not the remaster's FFT
  geometry: on our budget waves stay a shading effect.

The 8 wu ground texel is fine for foam because depth is bilinear and the foam
line is drawn where it crosses zero; cost is the fetch already made plus about
20 instructions on water pixels only.

### 4. Sky dome (`SkyDome`; see below on `SkyWeather`)

The stock ring stays. Round the eye, a whole sphere drawn first in each eye's
pass, with no depth test or write (`code/skydome.cpp`, math in
`mclib/sky_dome.h`): the fog colour from the nadir to just inside the ring's
bottom, the horizon colour from the horizon to just under the ring's top (the
ring, drawn after it, hides the seams), then graded to a zenith colour (the
horizon darkened by 35% and pulled toward the fog colour's hue). The horizon
colour is the mean of the rows of the mission's own sky textures where the
ring's highest vertices sample them. No new art: nothing to license. Night skies
(sky numbers 5, 8, 20, 21 by the remaster's grouping) take a zenith half as
bright. The fog colour changes with a day cycle, so the sphere is rebuilt when
it does. Seen in VR, the staged cutscenes and a wide view (`-benchfov`); a
flat camera at the game's own field of view sees only the ring. Not on the
tabletop, where the room is the sky (`gos_GetVRTabletop`). The untextured
`gos_vertex.frag` reads vertex colours without the `.bgra` swizzle of the
textured shaders, so the dome packs its colours to match.

The remaster's `SkyWeather` means its atmosphere and weather module, off by
default, and its HDRI sky is not a separate key. Reusing `SkyWeather` for our
dome would make one `options.cfg` mean two things, so the dome takes its own
key, `SkyDome` (bool), and `SkyWeather` is left for a weather feature. A CC0
HDRI (the remaster's ambientCG one) could later replace the cap on desktop; it
is not needed to fix the black.

### 5. Valley fog (`ValleyFog` 0-2)

Built (PR 4). A height term added to the fog the game already computes, no
extra pass, in the mission's own fog colour:

- **Why not a shader term.** Only the GPU-lit meshes compute fog per pixel
  (`calc_fog_factor`). The terrain's vertices (`quad.cpp`), the CPU-lit objects
  (buildings, trees, vehicles, mechs: one fog value each, passed to their
  shape with `SetFogRGB`), craters and missiles get theirs from the CPU, as a
  byte in each vertex's `frgb`. A term in `gos_terrain` alone would fog the
  ground and not what stands on it.
- **One helper for all of them** (`mclib/valleyfog.h`): `valleyfog::frgb(frgb,
  x, y, z)` adds the valley fog at a game-world point to that byte, called
  where each path already sets it (the four terrain vertices of a quad, the
  five `SetFogRGB` calls each frame, the crater and missile fog). The GPU-lit
  meshes take `valleyfog::at` at the object's origin in `mesh_params_.w` and mix
  toward the fog colour after `apply_fog`. Buildings and trees cache their
  height fog after the first frame; the valley term is added at the
  `SetFogRGB` call, every frame, so it follows the camera and the drift.
- **The floor**: at the first gameplay frame, from the terrain's vertex
  heights, the lowest ground within 1024 wu, then box-smoothed two samples
  each way (`mc2::valley_fog::floorOf`). Milliseconds; only on a mission with
  valley fog.
- **The amount** (`mc2::valley_fog::amount`): `h` above the floor (below it
  counts as on it); `exp(-h / (0.35 * thickness)) * smoothstep(0, 60,
  thickness - h)`; times `1 - coverage * (1 - noise)`, value noise on world xy
  in 900 wu blobs drifting at a few wu a second (render time, never the game's
  random numbers); times `smoothstep(150, 700, distance from the eye)`, so it
  sits in the distance and not on the camera; at most 0.85, so the ground
  shows through. Added to the fog byte as `byte * (1 - amount)`.
- **Colour.** Per-vertex fog has one colour, the fog render state, so the
  banks are the mission's fog colour (mc2_03: a grey, `AFB1B2`), not the
  remaster's pale blue.
- **Data**: a `[ValleyFog]` block in the mission FIT (`f Thickness`, wu;
  `f Coverage`, 0..1), absent (off) by default. Stock mc2_03 gets the
  remaster's values (220 wu, coverage 0.45) from a built-in table keyed by
  mission name, since we do not edit stock data.
- **Levels**: 1 Low thins it (amount times 0.7) with one octave of noise; 2
  High is two octaves. Not where `GenericAppearance` objects stand (the sky
  ring is one; nothing else on the stock maps).

## Options and defaults

In the shared render-options table (group 1's `GameOS/gameos/render_options.h`),
shown in MORE OPTIONS under Graphics. Changes to `GroundAo` apply at the next
mission (the bake runs at load); the rest apply at once.

| Key | Range | Desktop GL | GLES (Pi, Quest) |
|---|---|---|---|
| `GroundAo` | bool | 1 | 1 |
| `ImpactDecals` | 0-2 | 2 | 0 |
| `ShorelineLook` | 0-2 | 1 | 0 |
| `SkyDome` | bool | 1 | 0 |
| `ValleyFog` | 0-2 | 2 | 0 |

GLES defaults stay off until a person measures them on the Quest and the Pi
(`planning/HARDWARE-TESTS.md`).

## Rules kept

- Render only. `-deterministic` checksums at 3000 frames must not move:
  mc2_01 `b0a33e94`, mc2_03 `e8e233d2`, mc2_17 `34001205`, mc2_19 `ee06cdba`
  (confirmed on `pi-port` first). Decals never call `RandomNumber`; the bake
  reads the world and writes only textures.
- Both renderers: shaders valid as GLSL 4.20 and ES 3.10.
- No full-screen pass is added.
- Stock sun direction kept.

## Build order (PRs)

1. **This spec.**
2. **World position, `gos_terrain`, the ground term and the bake** (`GroundAo`):
   the biggest piece, and the base for the others. Bake math in a GL-free file
   (`mclib/ground_bake.{h,cpp}`) with unit tests: AO of a plane, a bowl and a
   ridge; a box's shadow length and direction; the multiplier formula; the
   re-bake rectangle.
3. **Sky dome** (built, PR 3).
4. **Valley fog** (built, PR 4): redesigned on the CPU fog paths (item 5).
5. **Shoreline** (built, PR 5): the foam terms, in the terrain shader.
6. **Impact decals** (built, PR 6): the decal ring (pool logic unit-tested).

Each PR: `check.sh` on both renderers, before and after screenshots with
`-bench` under llvmpipe on desktop GL and GLES, `/simplify` and `/code-review
high`, `PROGRESS.md`, `REMASTER-ALIGNMENT.md`, and its checks in
`HARDWARE-TESTS.md`.

## Verification

- Unit tests for the bake math and the decal pool.
- Shader validation (`scripts/validate_shaders.py`).
- The four deterministic checksums, unchanged, on both renderers.
- Screenshots under llvmpipe, GL and GLES, before and after.
- Bake time printed as `[GROUNDBAKE] <mission> <ms>` and reported in the PR.
- `-bench` frame time before and after on llvmpipe (not a Pi number).
- On a person's list: frame time on the Quest and Pi with each option on, and
  how the ground looks in the headset (`HARDWARE-TESTS.md`).

## Open questions

- Does the 2001 relief shadow in the colour maps line up with the mission's
  light on every stock map? If one is visibly off, the B channel could be
  applied to the colour map too, at half strength. Checked by screenshot in PR 2.
- Decided in PR 2: building and tree shadows are always baked (with a sun up),
  and the stock Shadows option weighs them in or out in the shader at once
  (a uniform), so it keeps meaning all object shadows.
