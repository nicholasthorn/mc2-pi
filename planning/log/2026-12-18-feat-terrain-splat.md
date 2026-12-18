# 2026-12-18 feat/terrain-splat: ground materials over the colour map

With detailed glTF buildings and the DropShip on the Quest, the ground was
the weakest thing on screen: sm_03's colour map has one pixel for every ten
game units. This adds the fourth option from the ground research: tiling
ground materials, blended by a per-map weight map, as the Vulkan remaster
does with its material layers.

## What it does

- A mod gives `<map>.splat` (RGBA weights over the whole map) and
  `<map>.layers` (four tiling materials, 2 x 2) beside the colour map, as
  TGA or KTX2. Mission `.fit` keys `SplatTilingFactor` (160) and
  `SplatStrength` (1). Documented in `MOD-TEXTURES.md`, "Ground materials".
- They are drawn in place of the detail texture, one pass, shader
  `gos_terrain_splat`, blended modulate 2x over the colour map: middle grey
  leaves it unchanged, so the colour map keeps its colour and baked light.
  The mip levels average each material to grey, so it fades with distance.
  `textureLod` with a level from the tiling's footprint, not `textureGrad`
  (cheaper on mobile GPUs) and not `texture()` (`fract` would pick the top
  level at the tile seams).
- GameOS: `gos_Alpha_Modulate2X`, `gos_Multitexture_TerrainSplat`; the
  renderer picks the splat material from that state.
- quad.cpp: a quad's detail reservation goes to the splat node when the map
  has one (`reserveDetail`), and the four detail sites queue the splat
  instead (`drawSplat`). Maps without the files draw as before.

## Data for sm_03 (test mod `hd`, not in the repo)

Weights worked out from the colour map itself (hue, saturation, brightness:
grass, dirt, rock, gravel; 1024 square); procedural tiling layers, 1024 each,
cooked UASTC with RDO to 3.9 MB. Generator kept in the session scratchpad.

## Verified

- Linux x64 desktop GL (WSL, llvmpipe): `check.sh` passed (build, unit tests,
  shaders, ratchet, cppcheck). sm_03 400 frames with and without the files:
  same `[STATEHASH] 82317b08`, no GL errors, screenshots compared.
- Shaders: `validate_shaders.py` (GLSL ES 3.10 and 4.20).
- Quest APK built and installed with the files; not yet seen in the headset.
- Not built locally: Windows MSVC, Linux arm64 GLES, Clang (CI).

## Open

- Cost on the Quest: llvmpipe ran 5.2 fps against 11.1 without (software
  rendering, so only a hint). Needs a headset look and a bench.
- The weights are from colour classification; a map generator could write
  them exactly.
- No anti-repeat (hex tiling); 144 units a repeat on sm_03.
