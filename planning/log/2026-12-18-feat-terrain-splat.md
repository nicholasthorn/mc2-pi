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
- The splat belongs to `TerrainColorMap` (`getSplat`), beside the detail
  texture. A file that is found but does not load (a KTX2 over 4 MB) turns
  it off, so the ground keeps its detail texture instead of going black.

## Polish, after the first headset look ("looks better, polish it")

- Anti-repeat: each material is sampled again at 0.37 times the scale,
  turned 37 degrees, and averaged with its contrast restored, so the two
  grids hide each other's repeat.
- Cost: materials under 3% of a pixel's weight fade out and are skipped,
  and the pass stops reading them where a whole tile covers under 16 pixels
  (they have mipped to grey there). The span inside each atlas quarter
  comes from the CPU.
- Better materials (grass blades in clumps, dirt with stones and cracks,
  rock plates, rounded gravel), from `scripts/make_terrain_splat.py`: it
  writes the weights from a colour map and the 2 x 2 layer atlas, and prints
  the basisu command for the KTX2. Tests in
  `scripts/tests/test_make_terrain_splat.py` (skipped without numpy and
  Pillow).

## Data for sm_03 (test mod `hd`, not in the repo)

Weights worked out from the colour map itself (hue, saturation, brightness:
grass, dirt, rock, gravel; 1024 square); procedural tiling layers, 1024 each,
cooked UASTC with RDO to 3.9 MB. Made with `scripts/make_terrain_splat.py`.

## Verified

- Linux x64 desktop GL (WSL, llvmpipe): `check.sh` passed (build, unit tests,
  shaders, ratchet, cppcheck). sm_03 400 frames with and without the files:
  same `[STATEHASH] 82317b08`, no GL errors, screenshots compared.
- Shaders: `validate_shaders.py` (GLSL ES 3.10 and 4.20).
- Quest: the first version seen in the headset ("looks better"); the
  polished one installed, not yet seen.
- Not built locally: Windows MSVC, Linux arm64 GLES, Clang (CI).

## Open

- Cost on the Quest: llvmpipe ran 5.2 fps against 11.1 without, 4.6 with
  the anti-repeat (software rendering, so only a hint). Needs a bench.
- The weights are from colour classification; a map generator could write
  them exactly.
- Anti-repeat is two rotated samples, not hex tiling; enough on sm_03 at
  144 units a repeat.
