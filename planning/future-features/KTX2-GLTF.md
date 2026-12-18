# KTX2 textures and glTF models

Status: spec, 2026-12-16 (item 18 of `REMASTER-ALIGNMENT.md`). "PRs" at the
end says what is built. Read against the Vulkan remaster
(`ThranduilsRing/mc2-vulkan-remastered`) at `c5bc87466`.

## In short

- **KTX2: build it.** A reader of our own, no new dependency beyond one public
  domain header (`bcdec`). A cooked texture works on every target: compressed
  on the GPU where the driver takes the format, decoded at load where it does
  not.
- **Basis Universal: built later (2026-12-18), at the user's request**, so that
  one file serves the PC, the Pi and the Quest. First judged not worth it:
  their reader accepts it, but none of their cookers writes it (one import
  script makes UASTC only as a step to BC7) and nothing they ship uses it.
  See "Basis Universal: design" below.
- **glTF: little or nothing to load today.** The `models.json` they ship is
  empty and their glTF buildings are an experiment that is off by default.
  What is useful without their PBR renderer is static props from a mod. The
  design is below; whether to build it now is the user's call.
- With no cooked file in the game folder or a mod, nothing changes: the same
  bytes reach the same GL calls.

## What the remaster's cookers write

| Tool | Output |
|---|---|
| `tools/mc2texcook` | RGBA8 (sRGB for colour, UNORM for normal and mask maps), full mips, stored |
| `tools/content_pipeline/texcook.py` | colour BC7 (tagged UNORM, holding sRGB bytes: "read raw at gamma 1.0"), emissive BC7 sRGB, normal BC5, AO/rough/metal BC7; full mips, stored |
| `tools/assets/bc_cook.py` | BC7 or BC5 recook of existing art, stored |
| `tools/assets/pack_assets.py` | a lossless copy of a TGA, PNG or JPG as Zstd-compressed RGBA8, named `<name>.tga.ktx2`, inside a `.mc2pak` |

All are 2D, one layer, one face, top row first. Their reader
(`RenderCore/KtxLoader.cpp`) also takes BC1, BC3, BC6H, and Basis files
(transcoded to BC).

**How the game finds one.** The sidecar of `a_x.tga` is `a_x.ktx2` in the same
folder (`mclib/texture_assets.cpp`). It is used when the TGA is absent, or when
the sidecar comes from a higher layer than the TGA. At the same rank the TGA
wins, so art edited after a cook is not hidden by the old cook.

**Models.** The game never finds a `.glb` by name. A mod lists them in
`data/model_overrides/models.json`: `replaces: "staticProp:<name>"` (or
`tree:`, `vehicle:`), a `source`, and optional levels of detail, a destroyed
state, worn and abandoned variants and PBR material slots. An override is
**render only**: collision, passability, line of sight and selection stay the
stock model's. A material's image name gives the texture (`roof` ->
`roof.tga`, with its sidecar). Nodes are baked; props have no animation. Mechs
go another way (`[Import]` in the mech's `.ini`, with a skeleton, through
Assimp), used by experiments only.

## What content exists

Counted in their checkout and in the file lists of their release
`vulkan-0.1.4` (directories only; the large `.mc2pak` files inside it were not
opened, and we do not read that container).

- **About 1,000 object textures** (`data/tgl/128/*.ktx2`): a BC7 recook of the
  stock 128x128 art. No gain in looks over our TGAs, and a small loss. The
  gain is memory, a quarter of the size, on GPUs with BC7.
- **About 85 terrain transitions** and 32 vehicle PBR maps, for their terrain
  and PBR shaders. Not usable here.
- Loose in the repo: a menu backdrop, 6 terrain layers, 12 vegetation cards, a
  moon normal map, an HDR sky.
- **glTF:** demo boxes of 12 to 72 triangles, 4 tree sources (4k to 509k
  triangles), a 107k-triangle cliff, small fixtures. One has a skin, none an
  animation. `models.json` as shipped is `{"overrides":[]}`. The mod
  `remastered-buildings` (231 buildings, three levels of detail, PBR) is
  experimental and off by default.
- Their campaign mods carry TGL models and TGAs, not glTF.

**So there is little real content to load.** What this step buys is:

1. mods written for the remaster with KTX2 textures load here;
2. higher-resolution packs at a quarter of the memory on the Quest, the Pi and
   the PC (a 1024x1024 texture: 1.3 MB with mips instead of 5.3 MB);
3. authored mips for object textures, which the flat game never had.

## Which formats each target can use

| | Windows, Linux x64 | macOS (GL 4.1) | Pi 4 (V3D) | Quest 2 (Adreno 650) |
|---|---|---|---|---|
| ETC2 | core since GL 4.3, often unpacked by the driver | no | yes, required by ES 3.0 | yes, required by ES 3.0 |
| ASTC LDR | rare | no | expected in current Mesa | yes |
| BC1, BC3 | yes | yes | listed by a user's Mesa 22 dump | not expected |
| BC7 | core since GL 4.2 | not expected | not listed | not expected |

ETC2 on ES is the specification's guarantee. The other GLES cells come from
public dumps and Mesa's feature list, not from our hardware, and
`PI-RENDER-PERF.md` says V3D has no BC at all. The code therefore **asks the
driver** and never assumes; the answer is logged once, and reading it on the
Pi and the Quest is in `planning/HARDWARE-TESTS.md`.

The plan's statement stands: BC7, which is all the remaster cooks, is not
usable compressed on the Pi or the Quest.

### Basis Universal, or a separate mobile cook?

| | Basis transcoding at load | A mobile cook (ASTC or ETC2 in KTX2) |
|---|---|---|
| Content | none exists | none exists; `toktx` or `astcenc` makes it |
| Code | transcoder 0.9 MB plus 1.6 MB of table sources, and Zstd 0.66 MB for UASTC | a format table |
| Licence | Apache-2.0 and BSD: two more notices | none |
| Load time | transcode every block of every texture | upload as stored |
| Quality | through an intermediate format | the encoder's best |
| One file for every target | yes | no, but see below |

**First decision (2026-12-16): a mobile cook, no Basis.** Reversed on
2026-12-18: the user asked for Basis, so a mod needs one file for every
device. The reasoning below stands for BC7 and ASTC files. One-file-for-all is already covered:
a BC7 file still loads on the Pi and Quest, decoded to RGBA8 (the memory a TGA
takes today, plus a third if it has mips). Only a pack that is big enough to
need compressed memory there needs the second cook.

Zstd on plain formats is left out for the same reason: those files live in
`.mc2pak`, which we do not read. Zstd on UASTC is read (below).

## KTX2: design

### Reader (`GameOS/gameos/utils/ktx2.h/.cpp`)

No GL, SDL or engine heap; unit tested and fuzzed. Written from the Khronos
KTX 2.0 specification, not copied.

- Input: bytes. Output: format, size, and for each level a span into the input.
- Accepts: 2D, one layer, one face, no depth, no supercompression, 1 to 4096
  pixels a side (the Pi 4's limit), one level up to the full chain, formats
  RGBA8, BC1, BC3, BC7, ETC2 (RGB8, RGB8A1, RGBA8) and the 14 ASTC LDR block
  sizes.
- Checks: every offset and length with 64-bit arithmetic against the file;
  each level's length equals what its size and format need; levels do not
  overlap the header or each other.
- The top row must come first: a file whose `KTXorientation` says otherwise is
  rejected, not drawn upside down.
- sRGB variants read as their UNORM twin: our renderer works in gamma space,
  and their colour cook is already stored that way.
- Rejected by name in the log: BC5, BC6H (no use without PBR or HDR), Basis
  HDR, Zstd on a plain format, arrays, cubes, 3D.
- `decode()`: RGBA8, BC1, BC3 and BC7 to RGBA8. ETC2 and ASTC have no
  decoder: a GLES driver always takes ETC2, and ASTC falls back to the TGA.

### Finding one (`mclib/txmmgr.cpp`)

Their rule, on our layers. Ranks, highest first: each mod layer, a loose file
in the game folder, an FST. For `<name>.tga`, `<name>.ktx2` is used when the
TGA is absent or of lower rank. `objectTextureName()`, which picks the
texture-size folder, accepts either file.

The rule is applied in one place, `MC_TextureManager::loadTexture`, so it
covers every texture named by a data file. Not covered: terrain colour maps
and their burn-ins, which are cut into tiles from raw pixels, and images read
straight by `TGAInfo` or `Image` (the mech and vehicle icon sheets, pilot
stills). Code that asks whether a texture is there uses `textureFileExists()`,
not `fileExists()`.

The file is checked when it is loaded, with the driver's answer to "can you
take this". **Any file that fails, is too large for the texture cache (4 MB)
or cannot be used here is logged once and the TGA is loaded instead.** The
upload later therefore sees only files that passed.

### Upload (`GameOS/gameos`)

- The driver takes the format: `glCompressedTexImage2D` per level. Otherwise
  decode, and upload as RGBA8.
- `GL_TEXTURE_MAX_LEVEL` is set to the levels the file has. With more than one
  the texture is minified trilinearly (and with 4x anisotropy), as VR's are; a
  TGA keeps today's filtering. VR generates mips for one-level RGBA8 as it
  does for a TGA; a compressed file should bring its own.
- **Solid textures** must not blend even if their alpha is below 255; a TGA
  has its alpha overwritten. Here the sampler does it: `GL_TEXTURE_SWIZZLE_A`
  = `GL_ONE` (GL 3.3, ES 3.0), so the file stays compressed.
- **`gos_Texture_Detect`** looks for a pixel with alpha below 255: formats
  without alpha are solid, decodable ones are scanned, ETC2 and ASTC with
  alpha count as alpha.
- **Locked textures.** Mech and vehicle paint, pilot pictures and parts of the
  interface lock a texture, read it, and often write it back. `Lock` decodes
  the stored file; `Unlock` of a write replaces the texture by a plain RGBA8
  one. ETC2 and ASTC cannot be decoded: a lock of one gives its size and black
  pixels and writes nothing back.
- **Painted textures** (mechs and vehicles, `uniqueInstance`) must be RGBA8.
  Paint replaces the pixels whose other two channels are exactly 0, and lossy
  compression makes those 1 or 2: a BC7 cook of a stock mech came out blue
  and red in place of its colours. Any other format is turned down and the
  TGA read; only when a mod has no TGA is the cooked file used, with a log
  line.

### Cost with no cooked files

One extra "does this file exist" per layer for each texture loaded. No change
to what is drawn.

## Basis Universal: design (2026-12-18)

One supercompressed file, ETC1S (BasisLZ) or UASTC LDR 4x4 (plain or Zstd),
turned at load into what the driver samples.

- **Transcoder:** Binomial's own (`thirdparty/basisu`, tag `v1_60`, the
  transcoder directory and the Zstd decompressor only, the remaster's version
  byte for byte), built as `mc2_basisu` with the targets we never ask for
  compiled out. No encoder.
- **Checked first** (`ktx2::parse`): format 0; the data format descriptor
  inside the file, its length field, colour model ETC1S (163) with BasisLZ or
  UASTC (166) with none or Zstd, linear or sRGB, alpha from its samples as
  the transcoder reads it; ETC1S global data inside the file, its codebook
  lengths adding up, and each level's colour and alpha slices inside that
  level; UASTC levels the length of their blocks, or with Zstd that unpacked
  length; no global data on UASTC. Then the transcoder's own `init` must read
  the same size, levels and alpha (`ktx2_basis.cpp`).
- **Target** (`ktx2::basisTarget`, from the driver's answer that the upload
  already asks for, `ktx2DriverFormats()`): desktop GL BC7, else BC1 (opaque)
  or BC3; GLES ASTC 4x4, else ETC2 RGB8 (opaque, as ETC1 blocks) or RGBA8
  EAC; else RGBA8. Desktop GL never takes ETC2 or ASTC from a Basis file: its
  drivers usually unpack them, so RGBA8 costs the same without a second loss.
  `MC2_BASIS_TARGET` forces one the driver takes, to compare them.
- **Rules kept:** a painted texture (mechs, vehicles) is not RGBA8, so a Basis
  file is turned down there when a TGA exists, and used with a log line when
  none does. Locking reads the pixels by transcoding the first level to RGBA8,
  so paint and the interface read real pixels (unlike ETC2 and ASTC files).
- **Damage is found before upload:** the check that decides between the file
  and its TGA (`gos_Ktx2Problem`) transcodes the file; one the transcoder
  turns down is logged and the TGA read. That check transcodes to the
  driver's target, the one the upload uses: the transcoder's failures differ
  by target (UASTC to ASTC repacks a block without decoding its pixels), and
  a texture that fails at upload ends the game. So each Basis file is
  transcoded twice when it is first loaded. The answer is kept per texture
  until the textures are flushed at the end of the mission
  (`CookedTextureVerdicts`), so terrain detail and water textures, which
  `terrtxm2.cpp` checks before loading them, are not checked again.
- **Alpha:** an opaque file stays opaque whatever it becomes (`Format::opaque`):
  ASTC cannot be decoded to look, so without this every opaque file sent to
  the Quest would be drawn as if it had alpha.

## glTF: design (static props only)

**Scope.** Buildings and trees named in `models.json`: the intact and
destroyed model. Left out, with the reason:

| Left out | Why |
|---|---|
| PBR material slots, normal, AO, emissive maps | needs their renderer, out of scope |
| `conditions` (worn, abandoned) | variants of the above, chosen by a Vulkan-only feature |
| `lods` | the first `source` is used; nothing shipped has them |
| Skinned mechs, `[Import]` | no content |
| `vehicle:` | no content |
| `.gltf` with side files, embedded images, sparse accessors, Draco, meshopt | `.glb` and textures by name are their documented route for mods |

**Reader** (`mclib/json_value.*`, `mclib/gltf_mesh.*`, `mclib/model_overrides.*`):
GL-free, unit tested, fuzzed. A small JSON tree plus the subset of glTF a
static mesh needs. cgltf (MIT, one 200 KB
header) would do it too, but `models.json` needs a JSON reader anyway and the
subset is small.

**Mapping onto our model layer.** Per mesh primitive, with the node's world
matrix applied:

- position and normal: `(-x, -y, z)`, or `(-x, y, -z)` for a record with
  `"upAxis": "y"`: their two conventions, both keeping the winding;
- texture v: `1 - v`; normals by the inverse transpose; a mirroring node
  reverses the winding;
- vertex colour black unless the mesh has `COLOR_0`: an ASE vertex with no
  colour is black too, and is lit the same way;
- texture: the base colour image's name with `.tga`, prefixed `a_` when the
  material is `MASK` or `BLEND`; looked for beside the model, then
  `data/tgl/<size>/`;
- at most 21,845 triangles a shape (our index buffers are 16-bit), so a larger
  primitive is split, and a limit on the whole model (32,768 triangles, 65,536
  vertices): the flat renderer transforms vertices on the CPU from fixed pools.

**Drawing.** The stock shape stays what the game measures, selects, marks
passable and hits. The override is attached to the stock shape types
(`TG_TypeMultiShape::drawnAs`, set by `ModelOverrideShapes::attach` in
`mclib/model_override_shape.*`): every level of detail of the intact shape
points at the model, and the stock wreck at the mod's wreck. Each instance of
those types (`TG_MultiShape`) makes the model's instance the first time it is
transformed or drawn, so the copies the game makes only to measure never get
one; it then moves, draws and shadows the model in its own place, giving it
its highlight, fog, lights-out and fade settings. A model's textures are
loaded once, with it, at mission load. Where the stock object has
no wreck, the building or tree says each frame whether it is wrecked
(`SetWrecked`), and the mod's wreck is drawn then. A shadow shape gives way to
the model's shadow. A model that fails to load is logged and the stock one
drawn. Animated buildings (a rotating node or animation data) keep the stock
model, with a log line; gates, turrets and the other appearance types are not
set up, though another appearance with still shapes would need only `load`
and `attach`. The modders' guide is `MOD-MODELS.md`.

**The decision.** This is a reader for untrusted files, changes to
`bdactor.cpp`, and a fuzz target, for which no finished content exists yet.
The user chose to build it now (2026-12-17), so our own campaigns can add
props made in Blender, where ASE was the only way.

## Untrusted files

KTX2, `models.json` and `.glb` come from mods. Each reader gets a fuzz target
(`tests/unit/fuzz/`), seeds made by a script here (no art of theirs), a
dictionary, a line in the replay test, `scripts/fuzz.sh` and `fuzz.yml`. The
decoder is fuzzed through the reader.

## Licences

- `bcdec` 0.98 (Sergii Kudlai): MIT or public domain, taken from the
  remaster's copy into `thirdparty/bcdec/`, with its licence text. One header,
  81 KB of source.
- Our reader is our own work from the specification. The sidecar rule and the
  axis conventions are behaviour, re-implemented; no code of theirs is copied.
- `basisu` transcoder `v1_60` (Binomial LLC): Apache-2.0, `thirdparty/basisu/`
  with `LICENSE` (2026-12-18). Its Zstd 1.4.9 decompressor: BSD,
  `thirdparty/basisu/zstd/LICENSE`. Release packages carry both texts.
- Not taken: the basisu encoder, zstd's compressor, Assimp (BSD),
  meshoptimizer (MIT), cgltf (MIT).

## Effect on each build

No new package, download or CMake option anywhere. Three C++ files in GameOS,
one of them the vendored decoder, and small hooks in the engine. Android: the
same files, tens of KB in the APK. macOS: its GL 4.1 has no BC7, so files are
decoded there.

Basis adds one library, `mc2_basisu`, built from the vendored sources on every
platform. Its objects are about 0.67 MB on x64 (the transcoder 589 KB, the
Zstd decompressor 94 KB; #310), with the formats the game never uses (PVRTC,
ATC, FXT1, EAC RG11, UASTC HDR) left out. That does not matter to a Pi or
Quest build whose binary is tens of MB.

## Verification

- Unit tests: each format's sizes, every rejected field, truncation at every
  byte, decoded blocks against known values, the lookup rule.
- `[STATEHASH]` at 3000 frames unchanged: mc2_01 `b0a33e94`, mc2_19
  `c69d4bf5`; screenshots identical with no cooked files.
- With a cooked file in a scratch mod: desktop GL and GLES under llvmpipe,
  compressed and decoded paths, compared with the TGA.
- On hardware (`planning/HARDWARE-TESTS.md`): what the Pi and Quest report,
  and an ASTC or ETC2 file on each.
- Basis: the seeds (`tests/unit/fuzz/make_ktx2_basis_seeds.py`, pictures drawn
  by the script, encoded with `basisu`) read, transcode to every target at the
  right sizes, and match the picture; BC targets decoded by bcdec match the
  transcoder's RGBA8; every damaged field and every truncation is turned
  down; the KTX2 fuzz target transcodes what it reads. A scratch mod with
  ETC1S and UASTC files under llvmpipe, desktop GL and GLES, against the TGA.

## PRs

| PR | What | State |
|---|---|---|
| 1 | This spec; the KTX2 reader, BC decoding, unit tests, fuzz target | landed, #299 |
| 2 | Lookup and upload on both renderers, with ETC2 and ASTC; how to cook (`MOD-TEXTURES.md`); hardware checks | landed, #302 |
| 3 | glTF static props (`MOD-MODELS.md`) | landed, #305 |
| 4 | Basis Universal ETC1S and UASTC, transcoded at load | in review |

## Sources

- KTX 2.0: <https://registry.khronos.org/KTX/specs/2.0/ktxspec.v2.html>
- V3D extensions, a user's dump: <https://gist.github.com/jvcleave/8657864>
- Mesa features: <https://docs.mesa3d.org/features.html>,
  V3D ASTC: <https://www.phoronix.com/forums/forum/linux-graphics-x-org-drivers/opengl-vulkan-mesa-gallium3d/1389935-raspberry-pi-v3d-driver-adds-native-astc-texture-compression-support>
- Adreno formats: <https://developer.qualcomm.com/sites/default/files/docs/adreno-gpu/snapdragon-game-toolkit/gdg/gpu/overview.html>
