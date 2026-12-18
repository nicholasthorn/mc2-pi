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

- `gos_SetSceneDraws`, on around `MC_TextureManager::renderLists` and the
  effects and weather after it (`code/gamecam.cpp`), marks the world's draws;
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
