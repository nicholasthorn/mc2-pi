# Graphics options from the remaster, group 1

The cheap group of the Vulkan remaster's graphics improvements, brought to our
GL 4.2 and GLES 3.1 renderers: each works on desktop, the Pi 4 and the Quest 2,
and each has an option under the remaster's `options.cfg` key and range
(`../mc2-vulkan-remastered/Gates/render_options.h`). Group 2 (baked terrain
shadows and ground AO, impact decals, shoreline, sky, valley fog) is
`GRAPHICS-TERRAIN.md`, and shares the options table below.

Render-only: the `-deterministic` checksums do not change (mc2_01 `f3938f5a`,
mc2_03 `e8e233d2`, mc2_17 `34001205`, mc2_19 `ee06cdba` at 3000 frames, desktop
GL under llvmpipe, `pi-port` at `74b8ebaf`; mc2_01 was `b0a33e94` before).

## The options table

`GameOS/gameos/render_options.h` holds every option of both groups: its key,
kind (on/off, a choice, a number), range, label, help, and whether the renderer
does anything with it yet (`built`). From that one table:

- `code/prefs.cpp` reads and writes every row to `options.cfg` (an option not
  built yet is kept, so a remaster `options.cfg` loses nothing);
- the MORE OPTIONS window draws a GRAPHICS section of the built rows;
- the renderer reads `mc2::render_options::current()`, and `generation()`
  tells it when to set its cached state again.

Defaults: a desktop GL build starts at the remaster's own. A GLES build (the Pi,
the Quest) starts with `leanDefaults()`: anisotropy 4x, gamma and brightness
neutral, the rest off, until someone measures them on the hardware
(`planning/HARDWARE-TESTS.md`, "Graphics options, group 1").

## 1. Anisotropic filtering and mip bias

`TexAnisoTerrain`, `TexAnisoProps`, `TexAnisoMechs` (0 trilinear, 1..4 = 2x to
16x) and `TexMipBias` (-1..1).

- A texture's class rides in its `hints` (`gosHint_ClassTerrain`, `Props`,
  `Mechs`), set by a `MC_TextureManager::ClassScope` where the terrain, the
  buildings and trees, and the mechs and vehicles load theirs. Anything else
  (the interface, effects, craters) keeps 4x where the GPU has it.
- Anisotropy comes from GL 4.6, or `GL_EXT_texture_filter_anisotropic` /
  `GL_ARB_texture_filter_anisotropic` (asked on GLES too); without either it is
  left alone. A level asks for 2^level, limited to the GPU's maximum.
- The mip bias is a shader uniform (`mip_bias`, the third argument of
  `texture()`), not `GL_TEXTURE_LOD_BIAS`, which GLES does not have. It is set
  per draw from the texture on unit 0, and is 0 for unclassed textures, so the
  interface never blurs.
- Anisotropy needs mipmaps: the flat desktop build now generates them as the
  headset build has (`setGenerateMipmaps(true)` in `gos_CreateRenderer`).

## 2. Brightness and gamma

`ScreenBrightness` (-2..2 stops) and `ScreenGamma` (0.6..1.6), applied in the
shaders that draw the world (`shaders/include/grade.hglsl`, uniform
`scene_grade`), not in a pass of their own: a full-screen pass costs a tiled
GPU (the Quest, the Pi) a whole frame's bandwidth.

- `gos_SetSceneDraws`, on in `GameCamera::render` from the sky to the
  weather (`code/gamecam.cpp`), marks the world's draws;
  the interface, text and movies are not changed. Every shader starts with a
  neutral grade, so a draw outside that path is never darkened.
- Brightness scales the gamma-encoded colour by 2^(stops / 2.2), as the
  remaster's exposure does in linear light; gamma is `pow(c, 1 / gamma)`.
- Per draw, the grade follows the blend: a draw that replaces or blends over
  the frame gets all of it; a 2x multiply pass (terrain detail, splat) only
  the gamma, around its middle grey, as the frame under it is graded already;
  an additive one (fire, lasers) only the brightness. That is close to, not
  the same as, grading the finished frame: alpha blends of two graded colours
  differ a little from the graded blend. At 0 and 1 nothing changes.

## 3. Weapon visuals

### ProceduralBeams

The stock laser sprites (`fx_laser01` to `04`) are drawn by `shaders/gos_beam.frag`
instead of their texture: a hot core and a softer body across the ribbon, with
lumps of light running along it, in the beam's own colour. The geometry is the
stock ribbon; a beam goes in the effects list with `MC2_ISBEAM`, which selects
the shader (`gos_Multitexture_ProceduralBeam`). Mod lasers with other textures
keep them.

### MissileModels and MissileTrail

`MissileModels` draws a missile shot as its salvo: one rocket for each missile
in the weapon's name ("LRM 20" is twenty; LRM 5, MRM 10, SRM 2 and one for a
Thunderbolt without a number), at most twenty.

- **The rockets** are cut from the stock mech-lab meshes of each launcher,
  already in `tgl.fst` (`mcl_mc_lrmrack`, `srmpack`, `thunderboltmissile`...):
  the connected parts of the mesh that make one rocket, the ones the
  remaster's own cut meshes are made of (`missile_salvo.cpp`,
  `rocketParts`). No new data: the cut is made when a mission first fires
  one, and drawn as the game's other shapes are, lit and fogged.
- **Their flight** is a function of the one bolt the game flies
  (`missile_salvo.h`, unit-tested): a rippled launch, the salvo fanning out,
  rising in an arc and weaving, and closing again onto the bolt as it lands,
  so every rocket arrives when the hit does.
- **`MissileTrail`** (0 thick, 1 slim, 2 slimmer) is the smoke behind each
  rocket, a puff wherever the rocket was a moment before, swelling and fading
  with age, and an exhaust glow at its tail. Nothing is kept from frame to
  frame.
- The bolt's own gosFX smoke still runs, as its `Execute` draws on the game's
  random numbers; only its `Draw` is skipped. The remaster's sideways jitter
  of the bolt (`weaponbolt_update.cpp`) is not taken: it changes the game.
- The rockets are drawn only in a frame whose update placed them, so a
  paused game hides them until it runs again.

## 4. VfxLitParticles

Smoke, dust and fire from gosFX take the scene's light (its ambient and half
its sun) instead of drawing at full brightness, so a night mission's smoke is
dark. A uniform, `scene_tint`, multiplies the colour in `grade.hglsl` for the
effects drawn by `theClipper->RenderNow()`; additive effects (fire, sparks)
are left alone, as light does not darken them. Off by default on every build:
it changes how every effect looks.

## 5. Upscaled movies

Assessed only: `HD-MOVIES.md`.
