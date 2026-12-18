# Compressed textures for mods (KTX2)

A mod can ship a texture as `.ktx2` in place of the `.tga`. It takes a quarter
of the graphics memory or less, brings its own mip levels, and works on every
build. This is for higher-resolution art: at the stock sizes a TGA is as good.

## Where it goes

Beside where the TGA would be, with the same name: `data/tgl/128/a_tree.tga`
becomes `mods/<id>/data/tgl/128/a_tree.ktx2` (mod folders:
`planning/future-features/MOD-FORMAT.md`).

- A mod's `.ktx2` replaces the TGA of the base game and of mods below it.
- With both in one folder, the TGA is read. Remove it, or the cook is unused.
- It works for models, effects, water and most interface art. Read as TGA only,
  with no line in the log: terrain colour maps, the mech and vehicle icon
  sheets, and the pilots' still pictures.

## Which format

| Format | Windows, Linux | Quest, phones, Pi | Use it for |
|---|---|---|---|
| Basis Universal ETC1S | BC7 | ASTC 4x4 on the Quest, ETC2 on the Pi | **one file for every device**, smallest download |
| Basis Universal UASTC | BC7 | ASTC 4x4 on the Quest, ETC2 on the Pi | one file for every device, better quality |
| ASTC 6x6 or 4x4 | falls back to the TGA on most cards | compressed | a Quest pack |
| BC7 | compressed | decoded at load: works, saves no memory | a PC pack |
| RGBA8 | as stored | as stored | **mechs and vehicles** |

- **Basis Universal** files are turned, when the game loads them, into the best
  format the graphics driver takes: BC7 (else BC1 or BC3) on a PC, ASTC 4x4 on
  the Quest, ETC2 on the Pi and other GLES devices, plain RGBA8 when none of
  these fits. ETC1S is small on disk but coarse; UASTC is close to the picture
  but about four times the size, less with Zstd.
- **Mechs and vehicles must be RGBA8.** The game paints them by finding pure
  red, green and blue, which lossy formats change. Any other format, Basis
  included, is ignored there when a TGA exists.
- With ASTC or ETC2, ship the TGA as well in a mod below yours, or make sure
  the base game has one: a driver without the format needs it. Basis files
  need no TGA beside them.
- At most 4096 pixels a side and 4 MB a file; the top row first.
- Not read: Zstd except on UASTC, BC4 to BC6H, HDR (UASTC HDR, ASTC HDR),
  arrays, cube maps.

## Making one

### Basis Universal

`basisu`, from [Basis Universal](https://github.com/BinomialLLC/basis_universal)
(Ubuntu and Debian: `apt install gpu-basis-universal`), makes both kinds from a
PNG or TGA. These two were run with basisu 2.0.2, and the files they made load
in the game:

```bash
basisu -ktx2 -linear -mipmap -file a_tree.png -output_file a_tree.ktx2           # ETC1S
basisu -ktx2 -linear -uastc -mipmap -file a_tree.png -output_file a_tree.ktx2    # UASTC, with Zstd
```

`-linear` keeps the colours as they are in the picture (the game draws in
gamma space, so it reads sRGB and linear files the same; without it the mip
levels are filtered as sRGB, which is also fine). `-quality 1` to `100` trades
size for looks; `-ktx2_no_zstandard` stores UASTC without Zstd.

Leave `-mipmap` off for a cut-out texture, one whose alpha is only holes,
such as a fence: the game draws those with an alpha test, and in the smaller
mip levels the holes average out, so a chain-link fence seen from the usual
camera height is drawn as solid panels. Stock TGA textures have no mip
levels on a flat screen.
Seen with every stock 128 object texture cooked both ways (mission mc2_01).

`ktx`, from [KTX-Software](https://github.com/KhronosGroup/KTX-Software) (4.3
or later), makes them too. These follow its manual and were **not** run:

```bash
ktx create --format R8G8B8A8_UNORM --encode basis-lz --generate-mipmap a_tree.png a_tree.ktx2           # ETC1S
ktx create --format R8G8B8A8_UNORM --encode uastc --zstd 18 --generate-mipmap a_tree.png a_tree.ktx2    # UASTC
```

The older `toktx` of the same package (not run either):
`toktx --t2 --encode etc1s --genmipmap a_tree.ktx2 a_tree.png`, and for UASTC
`toktx --t2 --encode uastc --zcmp 18 --genmipmap a_tree.ktx2 a_tree.png`.

### ASTC and RGBA8

`ktx` makes ASTC and RGBA8 from a PNG. Save the PNG with an alpha channel for
RGBA8.

```bash
ktx create --format ASTC_6x6_SRGB_BLOCK --generate-mipmap a_tree.png a_tree.ktx2
ktx create --format R8G8B8A8_SRGB --generate-mipmap madcat.png madcat.ktx2
```

It does not make BC7; the Vulkan remaster's cooker
(`tools/content_pipeline/texcook.py` there) does, on Windows.

These commands follow the tool's manual. They have not been run against the
game yet (`planning/HARDWARE-TESTS.md`).

## Checking it

The game's log (`mc2.log`) has a line with the formats the driver takes, one
with what Basis files become, and one for each cooked file it could not use,
with the reason:

```
[KTX2] the driver takes ETC2 ASTC
[KTX2] Basis Universal files are transcoded to ASTC 4x4
[KTX2] data/tgl/128/madcat.ktx2 not used: the game paints it, which needs the exact colours of RGBA8
```

`MC2_KTX2_DECODE=1` decodes BC files even where the driver takes them, to
compare the two. `MC2_BASIS_TARGET=bc7`, `bc`, `astc`, `etc2` or `rgba8`
transcodes Basis files to that format, when the driver takes it.

## Ground materials

The colour map of a map with 2304 pixels a side, like most, has one pixel for
every ten game units: a mech stands on a handful of them. A mod can lay
tiling materials over it, in place of the detail texture, with two files
beside the colour map (in `data/textures/`, named after it):

- `<map>.splat.tga` (or `.ktx2`): the weights, RGBA, one material a channel,
  covering the whole map with the colour map's orientation (top row the north
  edge). The four need not add up to 255; where all are 0 the colour map is
  drawn as it is. 1024 pixels a side is plenty.
- `<map>.layers.ktx2` (or `.tga`): the four materials, 2 x 2 in one square
  (R top left, G top right, B bottom left, A bottom right), each tiling.

The materials are drawn over the colour map with modulate 2x: middle grey
(128) leaves it as it is, 64 halves it, 255 doubles it. So the colour map
keeps the colour and the baked light, and each material should be a texture
around middle grey: its shading, stones, blades and cracks, with at most a
light tint. Far away the mip levels average each one to its middle, and the
pass fades out by itself.

Two keys in the mission's `.fit`, under `[Terrain]`:

```
f SplatTilingFactor = 160.000000   // material repeats across the map (default 160)
f SplatStrength = 1.000000         // 0 to 1 (default 1)
```

The pass is drawn when the terrain detail option is on, as the detail texture
was. Weights can be worked out from the colour map itself: sort its pixels by
hue, saturation and brightness into grass, dirt, rock and gravel, then blur a
little.
