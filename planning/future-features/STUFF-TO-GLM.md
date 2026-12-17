# Stuff math to glm

Status: done. G1 (#241) to G6 (#297) landed; "Left after G6" lists optional
cleanups. Step 10 of `REMASTER-ALIGNMENT.md`.

## Problem

`mclib/stuff/` carries Microsoft's 2001 math library: `Vector3D`, `Point3D`,
`UnitVector3D`, `Normal3D`, `Matrix4D`, `AffineMatrix4D`, `LinearMatrix4D`,
`UnitQuaternion`, `EulerAngles`, `YawPitchRoll`, `YawPitchRange`, `Radian`,
`Motion3D`, `Origin3D`, `Line3D`, `Ray3D`, `Plane`, `Sphere`, `ExtentBox`,
`OBB` and friends. The Vulkan remaster (`../mc2-vulkan-remastered`, pinned at
`c5bc87466`) replaced all of them with glm (4,416 `glm::` uses, 1,769
`Stuff::` left, nearly all of them the non-math parts: streams, containers,
`Scalar`, `Vector4D`, `Vector2DOf`, `RGBColor`). While we keep Stuff, every
remaster fix in mover, camera, gosFX or MLR code is a hand port.

Our use, outside `mclib/stuff/` (lines / files, 2026-12-14):

| Type | Lines | Files |
|---|---|---|
| `Vector3D` | 1,662 | 141 |
| `Point3D` | 727 | 120 |
| `LinearMatrix4D` | 410 | 64 |
| `Vector4D` (stays, as theirs did) | 246 | 65 |
| `EulerAngles` | 207 | 14 |
| `Matrix4D` | 143 | 71 |
| `UnitQuaternion` | 119 | 12 |
| `OBB` | 52 | 18 |
| `Plane`, `UnitVector3D`, `AffineMatrix4D`, `Normal3D`, `Line3D`, `ExtentBox`, `Radian`, `Sphere`, `YawPitchRange`, `Degree`, `SinCosPair` | 1 to 28 each | |
| `Motion3D`, `Origin3D`, `YawPitchRoll`, `Ray3D` | 0 (used only inside Stuff) | |

## Goal

Every Stuff math type replaced by glm the way the remaster did it, so its
math-touching fixes port mechanically, with **no change in game behaviour**:
the game-state checksum and the stock saves stay identical, and the GL and
GLES renderers, VR, Android and multiplayer keep working.

## How the remaster did it

Their step 5 (the C++23 plan), October 2026, in two halves:

1. **Op by op, S5.1 to S5.16** (`c9ff5eebf` .. `d45c7c33e`): glm brought in,
   exact wrappers and a Stuff/glm bridge, then the callerless Stuff API and
   the small types deleted one by one (`Origin3D`, `Motion3D`, `Degree`,
   `SinCosPair`, `Ray3D`, `YawPitchRoll`, `Radian`, `Line3D`, `Normal3D`,
   `YawPitchRange`, `ExtentBox`, `Sphere`, `Plane`), each replaced by a small
   `mc2::math::` type where it still had a user.
2. **The tail, S5.17** (`a87ced4ac` .. `fe107ea74`, 25 commits built
   together): `Vector3D`, `Point3D`, `UnitVector3D` became `glm::vec3`; the
   three matrices `glm::mat4`; `UnitQuaternion` `glm::quat`; `EulerAngles`
   `mc2::math::Euler`; `OBB` `mc2::math::Obb`. Done with a clang-query
   inventory of every member call and operator over the 288 files naming the
   types, rewritten by AST range. They found op-by-op porting cannot delete a
   type, so the tail went by type.

Their proof was a bit-identity corpus (unit test, Stuff op against glm op
over 100,000 seeded inputs per row) and their simulation digests and save
digests staying identical on four missions. The owner ruling of 2026-10-18
relaxed "exact" to "plausible and reviewed" for the tail except for byte
formats; three relaxations (glm `normalize` for the quaternion, `quat_cast`,
4-term matrix products) did not move their digests. **We do not take that
relaxation by default**: stock behaviour is kept, so every op on the
simulation side is exact or is the user's decision (see "Decisions").

### Their glm setup

- **GLM 1.0.1**, upstream commit `0af55ccecd98d4e5a8d1fad7de25ba429d60e863`,
  vendored unmodified (header-only, MIT), included by a path relative to
  `mclib/math/glm_config.h`, so every target that compiles an mclib source
  reaches it with no include directory of its own.
- **`mclib/math/glm_config.h` is the only way in.** It errors if any glm
  header came first, and defines:
  - `GLM_FORCE_PURE`: scalar code, no SIMD path that rounds differently
    (asserted: `GLM_CONFIG_SIMD == GLM_DISABLE`, no aligned gentypes, no
    `GLM_FORCE_INTRINSICS` / `GLM_FORCE_FMA`).
  - `GLM_FORCE_CTOR_INIT`: default constructors zero vectors and make
    matrices and quaternions identity. Stuff left members uninitialised; an
    ex-`AffineMatrix4D` `glm::mat4` has a fourth column Stuff never had,
    which must be (0, 0, 0, 1) before a product.
  - No `GLM_FORCE_QUAT_DATA_WXYZ`: `glm::quat` keeps x, y, z, w storage,
    which the animation cache's bytes rely on.
  - A pin: the build fails on any version but 1.0.1.
  - `static_assert` sizes of `quat` (16), `vec3` (12), `mat4` (64).
- **No `GLM_FORCE_DEPTH_ZERO_TO_ONE`, no `GLM_FORCE_LEFT_HANDED`**: depth
  range and handedness only matter to glm's projection and view helpers
  (`perspective`, `ortho`, `lookAt`), and engine code never calls them. The
  engine builds its own `cameraToClip`. A lint
  (`scripts/check-glm-convention.py`) forbids those helpers in engine code.
- **`cmake/Mc2SimFpContract.cmake`**: `/fp:precise`, and
  `-fno-fast-math -ffp-contract=off` on GCC and Clang, on every first-party
  file, so no compiler fuses `a * b + c` into an FMA in some files and not
  others.
- **`mclib/math/mc2_math.h`**: the exact wrappers (below).
  **`mclib/math/mc2_xform.h`**: the convention adapters for the matrices,
  quaternions, Euler angles and OBBs, each the Stuff body verbatim on glm
  types. **`mclib/math/stuff_glm_bridge.h`**: Stuff to glm conversions,
  moved to the unit tests with the Stuff math types (G6).
- Their later `sim_math.h` (OpenLibm kernels for `sin`, `cos`, `pow` in the
  simulation) **changes results on purpose** and is not part of this step.

## How we take glm

**Vendor GLM 1.0.1 in `thirdparty/glm/`**, unmodified, with
`mclib/math/glm_config.h` including it by relative path as theirs does. Our
in-tree third-party code already lives in `thirdparty/` (`stb`, `pl_mpeg`);
`3rdparty/` is where Windows users unpack `3rdparty.zip`. Only
`glm_config.h` names the path, so their other files port unchanged.

Why vendoring beats a package:

- **One version everywhere, which the identity proof needs.** Packaged glm
  differs by platform: Debian Bookworm (the Pi) and Ubuntu 22.04 / 24.04 ship
  0.9.9.8, newer distributions and Homebrew 1.0.x, the Android NDK has none.
  The corpus proves identity for one version and one configuration.
- **No dependency work on any platform.** Header-only and found relative to
  `glm_config.h`: no `ci.yml` apt line, no change to `3rdparty.zip` (so no
  LFS fetch), nothing in `scripts/android/` (the NDK build reaches it as the
  desktop does), nothing for macOS. The `BUILD-*.md` files get one line
  saying glm is vendored and nothing to install.
- **Small**: 3.2 MB, 431 files, no build step.

Per platform: Linux x64 (GCC, Clang), Linux arm64 (Pi, GCC 12), Windows
MSVC, macOS (AppleClang) and the Quest/phone NDK (Clang, arm64) all compile
the same headers in scalar mode. GLM 1.0.1 needs C++11 at least; we build
C++20 everywhere.

Settings we take as theirs: `GLM_FORCE_PURE`, `GLM_FORCE_CTOR_INIT`, the
version pin, x, y, z, w quaternions, no depth or handedness macros, the
convention lint (ported in G5, when matrices first become glm). The
floating-point contract is a decision (below).

## Matrix layout and handedness

**Storage needs no transpose.** Stuff `Matrix4D` stores
`entries[(column << 2) + row]`, column-major, and so does `glm::mat4`
(`m[column][row]`). So Stuff `M(r, c)` is glm `m[c][r]`, and the bytes are
the same: the bridge is a `memcpy`. `AffineMatrix4D` and `LinearMatrix4D`
are 4 rows by 3 columns (48 bytes, 12 entries, same indexing): to `mat4`
they gain a fourth column (0, 0, 0, 1). (Byte-wise that is `glm::mat3x4`;
the remaster chose `mat4` with the implicit column, and we follow them.)

**The convention is row vectors.** Stuff computes `p' = p * M` with the
translation in row 3 (`M(3, 0..2)`, glm `m[0][3]`, `m[1][3]`, `m[2][3]`).
glm's own helpers assume column vectors, so:

| Trap | glm default | Stuff meaning |
|---|---|---|
| Transform a point | `m * v` (column vector) | `glm::vec4(p, 1) * m`, or `mc2::math::transformPoint` |
| Transform a direction | `m * vec4(v, 0)` | `transformVector`: 3 products per component, as Stuff (a 4th `0 * m` term changes signed zeros and `inf * 0`) |
| Translation | `glm::translate` writes `m[3]` | row 3, entries `m[0..2][3]` |
| Quaternion to matrix | `mat4_cast` | the transpose: Stuff's rotation is `transpose(mat4_cast(q))` |
| Quaternion constructor | `glm::quat(w, x, y, z)` | `quatXYZW(x, y, z, w)` helper; never the raw constructor |
| Projection / view | `perspective`, `lookAt` (right-handed, clip -1..1 on GL) | the engine's own `cameraToClip`, never glm's |
| Product order | `A * B` | the same matrices multiply the same way: `C.Multiply(A, B)` is `A * B`; only the helpers above are transposed |
| Affine products | 4x4, 4 terms | Stuff skips the implicit column: 3 terms plus translation; exact port keeps 3 |

Axes: Stuff's base frame is forward +Z, left +X, up +Y (right-handed). The
game world (x east, y north, z up) is converted to it by hand where it is
used (for example `camera.cpp` writes `point.x = -v.x; point.y = v.z;
point.z = v.y`); those lines are ported verbatim, never folded into a glm
helper.

**What our renderers consume.** Little of this reaches GL directly. Game
geometry is transformed on the CPU into `gos_VERTEX` screen space, so the GL
and GLES backends mostly see no game matrix. The places that do:

- `mclib/txmmgr.cpp` `gos2my()`: copies `Matrix4D` / `LinearMatrix4D`
  entries into GameOS's own `mat4` (`GameOS/gameos/utils/vec.h`) for the
  shape and terrain shaders. `vec.h` is the renderer's own math and stays
  (the remaster kept its copy too); during the transition `gos2my` gets
  `glm::mat4` overloads reading the same 16 floats.
- `mclib/camera.h` / `camera.cpp`: `cameraToClip`, `worldToClip`,
  `clipToWorld` (`Matrix4D`), `cameraOrigin` and `worldToCameraMatrix`
  (`LinearMatrix4D`); and our VR members, which the remaster does not have:
  `gameClipToWorld`, `gameToEyeClip`, `vrGameOrigin`. The OpenXR eye poses
  arrive as plain floats through `gos_xr.h` and the GL-free
  `utils/vr_eye*` helpers, so the VR path changes only where camera.cpp
  multiplies Stuff matrices.
- `code/gamecam.cpp`: calls into the camera, holds `Vector3D` state.
- `mclib/mlr/`: transforms on the CPU (clipping, lighting), `LinearMatrix4D`
  and `Matrix4D` throughout.

**Where conversions sit during the transition**: one header,
`mclib/math/stuff_glm_bridge.h` (`toGlm`, `toVector3D`, `toPoint3D`,
`fromGlm`), called at the boundary of each converted module, and removed by
the module that converts the other side. G6 moved the bridge to
`tests/unit/stuff_reference/`, with the types.

## Known float differences between Stuff and glm

From the remaster's corpus, confirmed by ours in G1:

- `Vector3D::Divide(v, s)`: one reciprocal then three multiplies; glm
  `v / s` divides each component (1 ULP apart). Exact: `mc2::math::divide`.
- `Vector3D::Lerp`: `a + t * (b - a)`; `glm::mix` is `a * (1 - t) + b * t`.
  Exact: `mc2::math::lerp`.
- `Normalize`: Stuff multiplies by one reciprocal of the length; glm
  `normalize` multiplies by `inversesqrt`. The corpus pins a vector's
  `glm::normalize` identical, so it is used as is; a quaternion's is not
  (`normalizeQuat`).
- `Radian::Normalize`: double `fmod`, two intervals ((-Pi, Pi] static,
  [-Pi, Pi] member). Exact: `wrapAngleStatic` / `wrapAngleMember`.
- `Stuff::Sin`, `Cos`, `Arccos`, `Arctan`: bound to the float or the double
  C function depending on which `<math.h>` / `<cmath>` the file saw first:
  float (`sinf`) with GCC (corpus, 2026-12-14), double in MSVC files that
  saw only `<math.h>` (remaster). So the same Stuff call already rounds
  differently on Windows and Linux; each conversion keeps the binding the
  file had on each platform (`sinD` etc. where double), and the corpus
  prints the binding per CI platform.
- Affine products: 3 terms (Stuff) against 4 (glm `mat4`): signed zero and
  `inf * 0` differ. Exact adapters in `mc2_xform.h`.
- `GetApproximateLength`: with `USE_ASSEMBLER_CODE=0` it is `sqrt` of the
  squared length, the same as `glm::length` only if the corpus says so.

Any other op the corpus shows different on a simulation path is reported to
the user before it moves.

## Decisions

1. **Floating-point contract: decided (a), 2026-12-14, by the user; #247.**
   Before it we set no `-ffp-contract`, and on arm64 both
   compilers fuse `a * b + c` into one FMA instruction by default: GCC in
   C++ (its ISO-mode "off" default covers C only) on the Pi, Clang
   (`-ffp-contract=on`) on the Quest and phone NDK builds and macOS. x64
   has no FMA in our baseline ISA, so x64 builds never fuse. Fusing is
   decided per expression after inlining, so Stuff's out-of-line bodies
   and the same arithmetic as inline glm are fused differently. **CI
   measured it on G1 (2026-12-14)**: on Linux arm64 GCC and macOS arm64
   Apple Clang, rows identical on x64 differ, for example `vector.dot`
   (4,768 of 100,305), `vector.add-scaled` (8,537), `matrix.multiply`
   (89,954 on Clang), and the exact wrappers `transformPoint` (16,581) and
   `transformVector` (20,885) on GCC. So on arm64, every module that moves
   simulation math to glm would change the game's results unless fusing is
   off. Options:
   - (a) the remaster's contract, `-ffp-contract=off` (GCC/Clang) on every
     first-party file. A one-time change of results on arm64 builds (the
     Pi, Quest, phone, macOS) where today some expressions are fused; x64
     and Windows are unchanged. After it, each glm step is provable on
     arm64 as on x64.
   - (b) keep fusing, and accept that each glm step moves arm64 results by
     ULPs (stock behaviour on x64 kept, arm64 not provable).
   Multiplayer is host-authoritative (`NETWORKING.md`), so no
   cross-platform match is needed either way. Taken: (a), as its own PR
   (#247) before G3; x64 checksums unchanged. #247 also drops the identity
   corpus's own per-file `-ffp-contract=off`, which G1 needed until then.
2. **Relaxations.** The remaster's three relaxations (quaternion normalize,
   `quat_cast`, 4-term products) are taken only on render-only paths, or
   with the user's OK where the corpus shows a difference.

## Module order (one PR each)

Smallest blast radius first, following the remaster's order where it fits.

| PR | Scope | Remaster | Proof |
|---|---|---|---|
| G1 | glm vendored, `glm_config.h`, `mc2_math.h` exact wrappers, `stuff_glm_bridge.h`, the identity corpus (unit test). No game file changes. | harness, S5.1 | corpus; checksum (unchanged by construction) |
| G2 | Delete the Stuff math nothing outside Stuff uses: `Motion3D`, `Origin3D`, `YawPitchRoll` (folded into the notation-file quaternion conversions), `Ray3D`, `Degree`, the callerless members, and their legacy `*_test.cpp` self-checks. | S5.3, S5.5, S5.7, S5.9 | build, checksum |
| FP (#247) | The floating-point contract, (a): `-ffp-contract=off` on GCC and Clang; before G3. | S5.8 | checksum per platform, stated change on arm64 |
| G3 | Render-side matrix inverses and inverse transforms on glm (camera, txmmgr, VR overlay maths). | S5.2 | checksum, screenshots |
| G4 | The small types: `SinCosPair`, `Radian`, `Line3D`, `Normal3D`, `YawPitchRange`, `ExtentBox`, `Sphere`, `Plane` to `mc2::math::` types (mostly gosFX and MLR). G2 had left `Ray3D` and `YawPitchRoll` and the `*_test.cpp` self-checks; G4 took them. | S5.6, S5.7, S5.9, S5.10 to S5.16 | corpus rows, checksum, screenshots |
| G5 | The tail, by layer bottom-up: `mclib/mlr`, `mclib/gosfx`, `mclib` (camera, terrain, movers' engine side), GameOS shims and tools, `code/` (several PRs), `Viewer` and tests. `Vector3D`/`Point3D`/`UnitVector3D` to `glm::vec3`, matrices to `glm::mat4`, `UnitQuaternion` to `glm::quat`, `EulerAngles` to `mc2::math::Euler`, `OBB` to `mc2::math::Obb`, with `mc2_xform.h` and the convention lint. Each layer PR converts its own headers and leaves bridge calls in the layers above. | S5.17 | corpus, checksum, screenshots, Quest build |
| G6 | Take the Stuff math types and the bridge out of the engine (they stay as the identity test's reference); `Vector4D`, `Vector2DOf`, `RGBColor`, streams and containers stay, as in the remaster. | S5.17 end | build, checksum |

The remaster did G5 as one change set because a type change ripples through
every header that names it. Our layer-by-layer split needs the bridge at each
boundary; if that churn proves larger than the change itself in the first
layer (MLR), G5 falls back to their approach: one PR, many commits, built
together, with the checksum as the gate. That choice is made in G5a, with
numbers.

Out of scope: their `sim_math.h` (OpenLibm, changes results), the renderer's
own `utils/vec.h`, C++23.

## Proof for each step

- **Checksum.** `-bench` and `-deterministic` print `[STATEHASH]`, an FNV-1a
  over every mover's position, facing and status after the last fixed-step
  frame (`code/benchdirector.cpp`). For each PR, run mc2_01 and mc2_19 for
  3000 frames with `scripts/smoke.sh --deterministic` on the base
  (`pi/pi-port`) and on the branch, desktop GL and GLES, under llvmpipe in
  WSL. The four hashes must match base for base. A mismatch that cannot be
  explained stops the step and goes to the user.
- **Unit tests.** The identity corpus (`tests/unit/test_stuff_glm_identity.cpp`)
  holds a row per ported op: Stuff op against glm op over a seeded corpus,
  bit for bit; a REQUIRED row fails the build on one mismatch. New helpers
  get their row first (TDD).
- **Render-only modules** (MLR, gosFX, camera projection) do not touch the
  checksum. Their proof is the bench scenario's screenshots
  (`bench/mc2_19.fit`) compared byte for byte, base against branch, on
  llvmpipe.
- **Other platforms.** CI builds all four configurations; `smoke.yml` runs
  arm64 GLES. The Quest APK builds with each G5 PR; a headset run only on
  request.

## Verification so far

Baseline at `pi-port` 782c43d0 (2026-12-14, WSL Ubuntu 26.04, GCC 15,
llvmpipe, `smoke.sh --deterministic --frames 3000`), the same on desktop GL
and GLES and on both runs of each:

| Mission | `[STATEHASH]` |
|---|---|
| mc2_01 | `b0a33e94` |
| mc2_19 | `c69d4bf5` |

A later PR compares against these only if its base is the same commit and
the toolchain unchanged; otherwise it records a new base pair first.

G1: the identity corpus passes on GCC x64 (GL and GLES builds); CI covers
Clang, MSVC and arm64. No game file changed, so the game binary is the
base's.

G5a (#283, MLR and gosFX): `[STATEHASH]` unchanged on desktop GL and
GLES, twice each (mc2_01 `b0a33e94`, mc2_19 `c69d4bf5`), and the bench
scenario's four screenshots (llvmpipe, desktop GL, two runs each) are
byte-identical against `pi-port` d98a9d88, effects segment included. The
layer decision, with numbers: MLR alone left 2 errors above it (the
cameras), gosFX 137 in eight game files, all of one kind (effect placement
matrices and bounds handed to gosFX). Converting just those variables with
exact helpers was smaller than a bridge at each call, so the layer split
holds. The remaster's patches take plain glm by default ("P/R" in their
notes); ours does not where the corpus shows glm rounding differently:
their 30 matrix `*` products (7 MLR, 23 gosFX) are `multiplyAffine` /
`multiplyAffineFull` (plain glm differs on 2234 of 100000 general affine
products), the spin quaternion normalize is `normalizeQuat` (61770 of
100000 differ), effect bounds keep `OBB::Union` (`unite`, a new required
row), and their per-component `closeEnough` is Stuff's squared length.
Their vector `glm::normalize`, `glm::length` (for `GetApproximateLength`,
a plain `sqrt` in our port), dot and scaling are kept: the corpus pins them
identical. Inverses stay `glm::inverse` (G3). The MLR terrain classes,
never registered, are deleted (remaster 118c53413).
The Quest APK builds (2026-12-15, `scripts/android/build.sh`); not run on a headset.

G5b (the model layer: `tgl`, `msl`, `tglpp`): `[STATEHASH]` unchanged on
desktop GL and GLES, twice each, and the same four screenshots (desktop GL,
two runs each) byte-identical against G5a (74ac9052). Model and animation
files keep their bytes (`vec3` 12, `quat` 16, x, y, z, w). Every product is
`multiplyAffine` / `multiplyAffineFull`, or plain `*` for two full matrices
(a required row); the animation quaternions use `normalizeQuat`.
The Quest APK builds (2026-12-16); not run on a headset.

G5c (the actors): `[STATEHASH]` unchanged on desktop GL and GLES, twice
each, and the four screenshots (desktop GL, two runs each) byte-identical
against `pi-port` b9943185. The Quest APK builds (2026-12-16); not run on a
headset.

G4: `[STATEHASH]` unchanged on desktop GL and GLES, twice each, at the
end and after S5.6 and S5.10. Every replaced body is the Stuff one
verbatim, with a required corpus row against a copy of the deleted code
(wrap, polar-to-vector, box union, plane normal, offset, distance and
seen-by). The remaster's S5.9 digest test is not taken: its digest was
recorded on MSVC, and GCC's sinf/cosf give another (3cabe415ae7aa685),
so the bit identity rests on the line-by-line comparison of the two
conversion bodies with the deleted class. Rechecked after merging `pi-port`: against `pi-port` 863ec387
(with #248 and #266) the checksums are the same on both renderers, and the
bench scenario's four screenshots (llvmpipe, desktop GL, two runs each)
are byte-identical, as they were against 6e683aaa. #248 and #266 do not
move mc2_01 or mc2_19 at 3000 frames (#272's mc2_19 `90af67a0` is at 600).

G3 (#252): `[STATEHASH]` unchanged on desktop GL and GLES, twice each. The
bench scenario's four screenshots (llvmpipe, desktop GL) repeat exactly run
to run within each build, and differ base against G3 in 0.45 to 0.74% of
pixels, nearly all by 8 levels of 255 or less, only on object edges (trees,
mechs, beams): sub-pixel rounding of the new inverses. Terrain, HUD and
object positions are unchanged, so no inverted matrix carried a scale that
Stuff's transpose had got wrong. Quest 2 A/B: below, "Deferred
improvements".

## Deferred improvements

- **An exact rigid inverse for `msl.cpp`** (from G3's review). G3 replaced
  Stuff's `LinearMatrix4D::Invert` (a transpose plus offsets, valid only for
  rotation and translation) with `glm::inverse`, a general 4x4 inverse, in
  the per-node shape transform loop (`mclib/msl.cpp`, the four
  `childChain` `worldToShape` sites). Measured on the Quest 2 on 2026-12-14:
  base `a7068bb0` against G3 `1cea01ba`, alternated over two rounds, mono and
  stereo, the `bench/mc2_19.fit` scenario at 3600 frames. Both builds held
  72 fps in every run, and frame, logic and render ms overlapped completely
  (frame 13.94 to 13.96 ms in all eight). Only `shape_xform_ms` moved, the
  same way in all four pairs: 0.207 to 0.210 ms on base, 0.224 to 0.228 ms
  on G3, about +0.017 ms a frame (8% of that stage, 0.1% of the frame; each
  frame waits about 5.7 ms on the compositor). Parked as not worth a helper
  now. Pick it up if a heavier scene makes `shape_xform` matter: add
  `mc2::math::rigidInverse` (transpose the 3x3, negate the rotated
  translation) with a corpus row against Stuff's `Invert`, and use it at
  those sites. G5 is the natural place, when the matrices themselves move
  to glm.

- **G5 follow-ups found in G5a's review.** (1) The lint enforces the column
  convention but not the rounding helpers: a later `glm::normalize` on a
  quaternion, `glm::mix` or an affine `operator*` in `mclib/mlr`,
  `mclib/gosfx` or converted callers passes every static check. Add a
  check for the named functions (matrix `*` needs a named `multiplyFull` or
  an allow-list). (2) The 96 effect-placement blocks in `mech3d`,
  `weaponbolt`, `artlry`, `gvactor`, `missiongui`, `bdactor`, `carnage`,
  `terrobj` keep Stuff's steps (zero-angle rotation, then translation);
  one placement helper should replace them when those files convert (note
  the -0.0 Stuff's zero rotation writes at (0, 2)). (3) `Vector4D`'s glm
  clip transforms sit on the Stuff class; move them to `mc2_xform.h`
  before `Vector4D` goes. (4) Inverses that predate G5: per particle in
  the debris, point and spinning clouds' drag (constant per Execute), per
  tube profile in `Tube::Draw`, and a `worldToEffect` the MLR clouds
  compute and never read. (5) The cameras' `toGlm` at `StartDraw` runs
  every frame: the first bridge to go when the cameras convert. (6) `mclib/stuff/memorystream.hpp` now
  includes `mclib/math` (the glm stream records, declared before its
  templates): a bridge in the wrong direction, Stuff depending on the
  layer that replaces it. Move the records out of Stuff with G6.
- **G5d took the rest in one step.** After G5c only `Vector3D`, `Point3D` and
  the cameras' matrices were left outside Stuff: 1,576 type names but about
  530 operations, of a dozen kinds, each with a corpus row. Splitting it by
  header would have added bridges at most calls between `mclib` and `code/`
  to take them out again, so the two layers converted together (decision of
  G5a: fall back to one change when the bridges cost more than the change).
  What compiles either way but means something else was found by the
  compiler, not by eye: a temporary build marked glm's vector `==`, `!=` and
  division by a float as deprecated. It found 11 sites, now `closeEnough`
  (Stuff's comparison is tolerant) and `divide` (one reciprocal). A dot
  product (`a * b` in Stuff) does not compile as one, so it cannot slip by.
  `glm_config.h` now deletes those operators for good.
- **Left after G6.** `TG_Shape` still keeps a
  pointer to the camera's matrix, only for its position (a copy could go
  stale when a camera moves after `SetCameraMatrices`). The swap from game
  to model axes, `(-x, z, y)`, is written out at about 70 places: name it
  before the placement helper of follow-up (2), which takes its result; the
  5 point-light placements belong with that helper.

**G6: the types leave the engine**

- The Stuff vectors, matrices, rotations and OBB, with the bridge, moved to
  `tests/unit/stuff_reference/`. No game target compiles them. They stay as
  the reference the identity corpus compares glm against, so a new compiler
  or glm version cannot change results unseen. (The remaster keeps short
  copies of the old bodies in its test for the same purpose.)
- `mclib/stuff` keeps `Vector4D` (screen positions), `Vector2DOf`, the
  colours, streams and containers. The axis names and signs moved to
  `mclib/stuff/axes.hpp`.
- Deleted: `extentpoly` and eleven MLR files that were in no build, all gone
  from the remaster too.
- The slerp and sine tables `UnitQuaternion` built at startup are gone with
  it; nothing read them since G5. Startup no longer prints the statistic
  "Quat Slerp Count".
