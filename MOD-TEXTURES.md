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
| ASTC 6x6 or 4x4 | falls back to the TGA on most cards | compressed | a Quest pack |
| BC7 | compressed | decoded at load: works, saves no memory | a PC pack |
| RGBA8 | as stored | as stored | **mechs and vehicles** |

- **Mechs and vehicles must be RGBA8.** The game paints them by finding pure
  red, green and blue, which lossy formats change. Any other format is ignored
  there when a TGA exists.
- With ASTC or ETC2, ship the TGA as well in a mod below yours, or make sure
  the base game has one: a driver without the format needs it.
- At most 4096 pixels a side and 4 MB a file; the top row first.
- Not read: Basis Universal (`--encode`), Zstd (`--zstd`), BC4 to BC6H,
  arrays, cube maps.

## Making one

`ktx`, from [KTX-Software](https://github.com/KhronosGroup/KTX-Software)
(4.3 or later), makes ASTC and RGBA8 from a PNG. Save the PNG with an alpha
channel for RGBA8.

```bash
ktx create --format ASTC_6x6_SRGB_BLOCK --generate-mipmap a_tree.png a_tree.ktx2
ktx create --format R8G8B8A8_SRGB --generate-mipmap madcat.png madcat.ktx2
```

It does not make BC7; the Vulkan remaster's cooker
(`tools/content_pipeline/texcook.py` there) does, on Windows.

These commands follow the tool's manual. They have not been run against the
game yet (`planning/HARDWARE-TESTS.md`).

## Checking it

The game's log (`mc2.log`) has one line with the formats the driver takes, and
one for each cooked file it could not use, with the reason:

```
[KTX2] the driver takes ETC2 ASTC
[KTX2] data/tgl/128/madcat.ktx2 not used: the game paints it, which needs the exact colours of RGBA8
```

`MC2_KTX2_DECODE=1` decodes BC files even where the driver takes them, to
compare the two.
