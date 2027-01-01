# Aligning with the Vulkan remaster (keeping the GL path)

Status: in progress; the table below is the summary (updated 2026-12-28). Written 2026-12-13 from a read of
`ThranduilsRing/mc2-vulkan-remastered` at `c5bc87466` (checked out as
`../mc2-vulkan-remastered`) against `pi-port`.

## Where it stands (2027-01-01)

Their `main` was last read on 2027-01-01, at `1d95a99dd3`. It was force-pushed
since the read before: the commit that one stopped at, `8f8195664`, is now
`b5ac7963cb`. Of what came after it, the faults that the stock game or a
working mod can meet are in four branches: orders and saves (#421), menus and
campaign (#422), keys, HUD and sound (`fix/remaster-keys-sound`), scripts and
mod data (`fix/remaster-mod-scripts`). Left out: what only a damaged file can
set off, and their changes to how the stock game plays (AI target choice, pivot
direction, wrecks that count as salvage, destroyed buildings that open paths):
the user's decision.

| Item | State | Landed | Open |
|---|---|---|---|
| 0 Decisions | made | | |
| Back-ported crash, data and leak fixes | landed | #211 | |
| 4 Mod format | landed | #213 | |
| 5 Campaign import | landed | #216 | |
| 6 Saves | landed (docs) | #214 | |
| 7 Settings | landed (docs) | #215 | |
| 8 C++ standard | C++20 landed; C++23 not started | #212, #217 | |
| 9 SDL3 | landed; hardware checks not run | #219, #234 | |
| 10 Stuff to glm | G1 to G4, fused multiply-add off (#247), G5a (MLR and gosFX), G5b (the model layer, `tgl` and `msl`), G5c (the actors), G5d (the rest of `mclib` and `code/`) and G6 (the Stuff types deleted) landed | #241, #242, #247, #252, #274, #283, #289, #293, #295, #297 | optional cleanups only (`STUFF-TO-GLM.md`, "Left after G6") |
| 11 Modernisations | ratchet, gates, logging and all six heap slices landed | #218, #221, #222, #223, #228, #229, #238, #239, #240, #243, #244, #245 | |
| 12 Tests | landed: five batches, the MC2X map limit fix, the gameplay fixes (seven fixed, difficulty kept) and the capture-or-destroy failure conditions; no bugs left open (`REMASTER-TESTS.md`) | #220, #225, #233, #237, #248, #249, #266 | |
| 13 File splits | landed: all five splits (`FILE-SPLITS.md`) | #272, #273, #275, #276, #277 | |
| 14 Pure-logic headers | landed (taken as MIT under their `LICENSES.md`) | #232 | |
| 15 30 Hz tick | landed: the clock and the split update (step 1), game speed 0.25x to 4x (step 2), drawing between ticks with flat play on the tick (3a, 3b) and VR running the game every headset frame (3c), and nodes, shots and a followed unit drawn between ticks (step 4); headset checks not run | #308, #313, #318, #337 | |
| 16 Battle Value, rules, Magic AI | Magic AI, spec, mech-bay Battle Value, the rules core, the live AI / C-Bill / salvage rules, the saved brain library, pilot skill weight, called shots, damage and weapon ranges landed; the GAME RULES screen landed; the alpha strike and its two heat knobs built (`ALPHA-STRIKE.md`); weapon supply built (`WEAPON-SUPPLY.md`) | #230, #231, #235, #250, #264, #269, #282, #286, #291 | |
| 17 ImGui | landed: the overlay (`gos_overlay`), GAME RULES, MORE OPTIONS and the MODS window with each game's campaigns (`OPTIONS-AND-PICKER.md`); hardware checks not run | #288, #291, #300, #301 | |
| 18 KTX2 and glTF | landed: spec (`KTX2-GLTF.md`), the KTX2 reader, cooked KTX2 textures on both renderers (`MOD-TEXTURES.md`) and glTF static props (`MOD-MODELS.md`); hardware checks not run | #299, #302, #305 | |
| 19 Movies, crash reporter, editors | crash bundle built (`CRASH-BUNDLE.md`, #312), with a stall dump (`STALL-DUMP.md`); hardware checks not run; FFmpeg movies declined (ours play everywhere through `pl_mpeg`); editors deferred | | |
| 20 Graphics options | group 1 (`GRAPHICS-OPTIONS.md`): the options table, anisotropic filtering and mip bias, brightness and gamma (#322, landed); procedural beams, lit particles, missile models and trails (#323); upscaled movies assessed and left out by the user (`HD-MOVIES.md`). Group 2 (`GRAPHICS-TERRAIN.md`), landed: baked ground shadows and AO, impact decals, shoreline, sky dome, valley fog. Hardware checks not run | #322, #323, #328, #332, #334, #335, #338 | |

Related, not a numbered item: one Quest app for stock, Omnitech and MC2X,
with a MODS picker and saves per mod (#224, landed). SDL3 has run on the
headset from its branch: four runs passed at the same frame rate as SDL2.

## Problem

The remaster (the successor to `mc2-opengl-remastered`) carries a steady
stream of crash fixes, stock-bug fixes, mods and gameplay features, but its
tree has moved far from ours: C++23, SDL3, glm in place of Stuff, a mod
filesystem, and game files split up (404 files in `code/` that we do not
have, such as `ablmc2_*`, `controlgui_*`, `gvehicl_*`, `group_*`). Every
back-port today is a hand translation. It also moves fast: about 6,900
commits in the month to 2026-12-13.

Rebasing onto it is ruled out: its renderer is Vulkan only, needs
desktop-class features (8192 textures, draw-indirect-count, subgroup compute,
descriptor indexing) and has no Android or Pi build. The aim instead is to
make the shared code look like theirs, so their fixes, mods and features come
across with little translation, while our GL and GLES renderers, VR and the
Android build stay ours.

## Scope

In: language standard, libraries, data and mod formats, settings names, test
cases, file layout of the game code, pure-logic features.

Out: their Vulkan renderer and anything that needs it (ray-traced shadows,
PBR terrain, FFT water, HDR, GPU-driven culling). Where a feature exists on
both sides (quality presets, render options), use their setting names and
our implementation.

## Affected areas

Build/CI (standard, dependencies), platform (SDL3), engine (math library,
heap, logging, mod filesystem), game (file splits, rules), data (mod and
campaign layout, KTX2/glTF), tests. The GL and GLES renderers change only
where the math library or SDL3 reach them.

## Approach

Foundations before code: copying their code file by file cannot keep up with
their rate of change, but matching their language, libraries and formats
makes each later port mechanical.

### 0. Decisions (made 2026-12-13)

The rule for every step: **align only where no feature is lost.** Where
our version does more than theirs, ours stays and only the names, formats
or layout around it move towards theirs.

1. **Easy merges from `alariq/mc2` are given up.** Renames and file splits
   that follow the remaster's layout are allowed (`CLAUDE.md`,
   `.claude/rules/code-conventions.md`). Wholesale reformatting is still
   not.
2. **Snapshot: `c5bc87466`** (their `main` on 2026-12-13). Move it forward
   only when we choose to, not continuously.
3. **Multiplayer: ours stays.** Theirs is a two-player lockstep core
   (`code/net/lockstep.*`, about 180 lines, on ENet) that their default
   build leaves out (`MC2_MULTIPLAYER OFF`). Ours plays full games on the
   local network on PC and Quest, with the lobby, the original screens,
   game modes, mech selection and chat (`NETWORKING.md`). Re-check if
   theirs becomes playable; cross-play is not a goal.

### A. Data and formats

4. **Mod format** (M): `mods/<id>/mod.json` (`"schema": "mc2-mod/1"`, id,
   version, type, dependencies) and their layered resolver (active mod, its
   dependencies, base data, FST archives). Repackage Omnitech and our
   campaigns as mods. Their data-only mods (Magic Brain AI, gamesys tweaks)
   then run here.
   *Status: landed, #213 (`7380de67`)* (spec `MOD-FORMAT.md`). `-mod <id>`,
   `MC2_ACTIVE_MOD` or `MC2_MOD_DEPS`; dependencies depth first, as theirs.
   The resolver covers `File::open`, `fileExists`, FSTs, `mc2res.dll`, gos
   file reads and sound. The whole mod folder overlays the game folder (a
   superset of theirs, which maps only `data/`); `options.cfg`,
   `system.cfg` and saves are never taken from a mod, and caches made in a
   modded run go to `mods/<top>/`. `scripts/make_mod.py` turns a whole-folder
   install into a mod. Omnitech as a mod passes Clan Wars 1, Desert Fox 1,
   `a_0_1` and the three Omnitech UI walks; their `magic-gamesys-tweaks`
   plays; `magic-brain-1.45` waits for item 16. Directory listings are not
   layered (MP maps, insignia, variants), except the campaign list (item 5). With no mod active nothing
   changes.
5. **Campaign import** (S to M): make `../mc2-campaigns` output match their
   `import-campaign` / `tools/mc2_import` layout.
   *Status: landed, #216 (`d4cb273f`).* `build_campaign.py --as-mod`
   writes `mods/<id>/` with `mod.json` (`"type": "campaign"`), checked
   against the layers the game reads; New Campaign lists each layer's
   campaigns. Thorin as a mod plays `th01` and `th03`. Open: the Thorin UI
   walk stops at pilot ready (the same with a whole-folder copy), and
   `build_media.py` into a mod folder is untested.
6. **Saves** (S): theirs keep the stock format; confirm ours does, and aim for
   saves that load in both.
   *Status: landed, #214 (`f6aadb48`), docs only* (`SAVE-COMPAT.md`). Ours is stock plus
   deliberate extensions (`[HiredPilots]`, `[MC2XCampaignGlobals]`, int32
   widening, airlift, 50 global paths); theirs is `MC2SAVE.V2` with larger
   structs, so neither loads the other's saves. No accidental divergence.
7. **Settings** (S): their `options.cfg` keys and game-rule names wherever
   the setting is the same.
   *Status: landed, #215 (`0ebb0b13`), docs only* (`SETTINGS-COMPAT.md`). All 31 shared
   keys and the game rules already match in name and meaning; ours only:
   `DisplayNumber`, `VRTabletop`; theirs: 71 render options. Nothing renamed.

### B. Foundations

8. **C++ standard** (S, then M): C++11 (`-std=c++0x`, `CMakeLists.txt`) to
   C++17 via `CMAKE_CXX_STANDARD`, then 20 (their minimum), then 23. Fixes
   needed: `register` (4 files), `std::auto_ptr` (3 files). Pi OS Bookworm's
   GCC 12 lacks parts of C++23; Trixie's GCC 14 has them.
   *Status: C++17 landed (#212), then C++20 on every compiler (#217).* To do:
   C++23, once the Pi's compiler and the Quest NDK's libc++ cover what their
   code uses (see Open questions).
9. **SDL2 to SDL3** (M), with SDL3_mixer and SDL3_ttf: GameOS window, input,
   sound and the Android build, which must keep working on the Quest. Update `ci.yml`, `3rdparty` and the three
   `BUILD-*.md` files.
   *Status: done (PR #219).* SDL 3.4.20, SDL_mixer 3.2.4, SDL_ttf
   3.2.2 (their vcpkg versions) through `cmake/mc2_sdl3.cmake`: an installed
   package, SDL's VC zips on MSVC (`3rdparty.zip` unchanged), or the pinned
   sources built static at configure time and cached in CI (no distribution
   has SDL3_mixer 3.x). Sound keeps SDL2_mixer's levels on a track per
   channel. Desktop GL and GLES smoked in WSL, the Quest and phone APKs
   built; audio, fullscreen, DPI and the headset wait on a person
   (`HARDWARE-TESTS.md`). The build tidy-up landed (#234): one CI setup
   step, the version pins in `cmake/mc2_sdl3.cmake` only (the Android build
   reads them there), no repeated links. To do: the hardware checks in
   `HARDWARE-TESTS.md` under "SDL3 (#219)"; on X11 the window may open at a
   different size than with SDL2.
10. **Stuff to glm** (L): they have 4,416 `glm::` uses and 1,769 `Stuff::`
    left. One module at a time, with the bench's game-state checksum proving
    each step changes nothing. Watch matrix layout and handedness.
    *Status:* plan in `STUFF-TO-GLM.md` (six PRs, G1 to G6, in the
    remaster's order). G1 (#241, landed): GLM 1.0.1 vendored in
    `thirdparty/glm`, `mclib/math/` (config, exact wrappers, bridge) and an
    identity test against Stuff; no game code uses glm yet. G2 (#242,
    landed): the unused `Origin3D`, `Motion3D` and `Degree` deleted.
    Baseline `[STATEHASH]` at 3000 frames, the same on GL and GLES: mc2_01
    `b0a33e94`, mc2_19 `c69d4bf5`; G2 matches it. On arm64, GCC and Clang
    fuse `a*b+c` by default and fuse Stuff and glm code differently, so
    some results differed by a few bits on the Pi and the Quest. Decided
    2026-12-14: `-ffp-contract=off` for the whole build (#247, before G3;
    x64 unchanged, arm64 results shift once, then glm matches Stuff
    everywhere). G3 (#252, landed): the 37 render-side inverses on glm;
    checksums unchanged, screenshots differ only by sub-pixel edge
    rounding, no cost on the Quest beyond 0.017 ms a frame. G4 (#274,
    landed): `SinCosPair`, `Ray3D`, `YawPitchRoll`, `Radian`, `Line3D`,
    `Normal3D`, `YawPitchRange`, `ExtentBox`, `Sphere` and `Plane` gone
    (S5.6, S5.7, S5.9 to S5.16), with the 25 legacy self-checks; the
    survivors are `mc2::math` types with the Stuff bodies verbatim;
    checksums unchanged. G5a (#283, landed): MLR and gosFX on glm,
    from the remaster's patches with exact helpers wherever plain glm
    rounds differently; checksums and screenshots unchanged. G5b (#289,
    landed): the model layer (`tgl`, `msl`) on glm. G5c (#293, landed):
    the actors' own math (mechs, vehicles, buildings, trees). G5d (#295,
    landed): the last vectors and matrices, in `mclib` and `code/`. G6
    (#297, landed): the Stuff math types leave the engine and stay only
    as the identity test's reference.
11. **Smaller modernisations** (M each): the engine heap replaced by the C
    runtime allocator and standard containers; one `std::format` logging
    facade; `MC2_*` environment switches as their typed gate table
    (`Gates/`); their `tools/cxx17_ratchet`, which counts legacy idioms per
    directory and lets the counts only go down.
    Status (2026-12-14):
    - The ratchet: landed (#218).
    - The gate table: landed (#221).
    - The logging facade: landed (#222), on our own `std::format`-shaped formatter
      until the Pi's GCC has `<format>`. Only a first slice of call sites
      uses it; the rest move over time.
    - The heap (plan: `HEAP-TO-CRT.md`): slices 1 to 3 landed (#223, #228,
      #229), and the dead `BitFlag` / `ByteFlag` were removed (#238).
      Slices 4 to 6 landed on 2026-12-14, peak memory the same as before
      on three missions: slice 4, the per-class operators (#239, #240);
      slice 5, about 440 call sites to `malloc` / `free`, then `UserHeap`
      and the named heaps go (#243, #244); slice 6, the `system.cfg` heap
      sizes read and ignored (#245).
    - The blocks the old heaps leaked are freed and `HeapManager` is gone
      (branch `heap-leak-fixes`), and so are the `Stuff::MemoryBlock`
      pools (branch `heap-memoryblock`); `GlobalMap` holds its buffers
      in `std::vector` stores, as theirs does (branch `heap-containers`).
      Left for later: the
      `system.cfg` heap sizes, which could stop being read (deferred
      2026-12-14, `HEAP-TO-CRT.md` slice 6).
12. **Tests** (M, ongoing): take their doctest cases (about 3,000) wherever
    the code under test matches ours.
    *Status:* the inventory (`planning/REMASTER-TESTS.md`) and the
    file-format batch landed (#220), with the CSV last-row fix (approved
    2026-12-13). The engine batch (#225) and the game crash batch (#233:
    empty campaign files, short file names, radio, sensor, HUD and
    gate-save guards) landed, then the last crash batch (#237: carnage
    slots, movie mode after an early outro, a doubled radio cue, path-map
    header and area limits; tests can now compile a single game function).
    The eight stock-gameplay bugs were decided 2026-12-14: seven fixed in
    #248, with a protected-unit objective found alongside
    (medium weight class, `getPathExists`, objective flags, zero-threat
    targets, vehicle capture, ABL arrays, campaign results); the enemy
    difficulty modifier kept as shipped. Many of the remaining remaster
    tests come with item 14.

### C. Code layout (after B)

13. **Split our big game files along their boundaries** at the pinned
    snapshot (`ablmc2`, `controlgui`, `gvehicl`, `group`, `mover`), so their
    fixes apply file for file (M). Our additions (multiplayer, VR, MC2X and
    Omnitech support) move with the code they sit in.
    *Status: all five split and landed:
    `group` #272, `gvehicl` #273, `controlgui` #275, `mover` #276, then
    `ablmc2` #277. Map and rules in `FILE-SPLITS.md`. `[STATEHASH]` unchanged on
    desktop GL and GLES after each.*
14. **Adopt their pure-logic headers as they are** (S each): `game_rules`,
    `heat_model`, `economy_rules`, `battle_value`, `difficulty_estimate` and
    others. Check each file's licence first.
    *Status: landed, #232.* `game_rules`, `heat_model`, `economy_rules`,
    `battle_value` (and tiers), `difficulty_estimate`, `dropweight_rules`,
    `attack_goal_rules`, copied byte for byte with 71 of their test cases;
    nothing in the game calls them yet. To decide: the files carry no
    licence marking and were treated as MIT under their `LICENSES.md`.
    Item 16 must define the two functions `game_rules.h` declares that only
    the remaster defines.

### D. Features that fit the GL path

15. **Fixed 30 Hz simulation tick** with 0.25x to 4x speed (M). We already
    have a fixed step for `-bench`, the VR path worker and multiplayer's
    game step; all three must keep working on it.
    *Status: spec landed (#308, `SIM-TICK.md`). Step 1 in #313: the
    remaster's `sim_tick_clock.h`, `Mission::update` split into a frame and
    a sim part, ticks in VR, `-bench` and `-deterministic` only (flat play
    waits for step 3, the user's decision); `[STATEHASH]` baselines changed
    once there; landed. Step 2 in #318: game speed, 0.25x to 4x, from
    a button in the minelayer's square, `[` and `]`, or `MC2_SIM_SPEED`;
    always 1x in multiplayer; flat play ticks at any speed but 1x (the
    user's decision). Step 3 (drawing between ticks, VR every frame) to do.*
16. **Battle Value, the game-rules dialog, the Magic AI mod** (S to M; need
    items 4 and 14).
    *Status: the Magic AI mod landed (#230): it runs with
    `-mod magic-brain-1.45` through `tdebugstring` and
    `scripts/magic_brain_compat.py`. Battle Value in the mech bay
    (ESTIMATED DIFFICULTY) landed (#235); on stock data its
    ratings match the remaster's exactly (Atlas Prime 3073, Mad Cat Prime
    3500, Urbanmech Prime 634). The spec for Battle Value, the rules and
    the dialog (#231, `GAME-RULES.md`) records the four decisions
    (2026-12-13): campaign saves gain a `[GameRules]` block when a rule is
    not stock; a mod's rules file may change rule defaults; new campaigns
    keep stock rules; the AI rule, C-Bill multiplier and salvage go live
    first. #235 was its part 1; part 2, the rules core (`options.cfg`
    keys, mod rule files, the save block, the published snapshot), landed
    (#250). Part 3's live rules (AI Magic Enhanced, C-Bill multiplier,
    salvage) landed (#264), then the brain library recorded in saves (#269),
    pilot skill weight and called shots (#282), damage and weapon ranges
    (#286), and the GAME RULES screen on item 17's overlay (#291).*
17. **ImGui overlays** (M): options window, mod and campaign picker, and
    the GAME RULES dialog of item 16; ImGui has a GL3/GLES3 backend.
    *Status: the overlay itself (`GameOS/gameos/gos_overlay.h`): ImGui
    1.91.8, the remaster's version, unmodified in `thirdparty/imgui`, drawn
    last into the interface's frame, which VR shows on its panel, and fed
    from the pointer GameOS already gives the game (mouse, finger or VR
    controller) instead of ImGui's SDL backend. Modal: the game sees no
    buttons or keys meanwhile. `MC2_OVERLAY_TEST=1` opens a test screen.
    Landed (#288), and the GAME RULES screen on it (#291). The options
    window and the picker are specced in `OPTIONS-AND-PICKER.md`.*
18. **KTX2 textures and glTF models** from their content cooker (M to L).
    Their textures are BC-compressed: desktop GL can use them, GLES on the
    Pi and Quest cannot, so mobile needs ASTC or ETC2 cooked separately.
    *Spec: `KTX2-GLTF.md`.*
19. Lower priority: FFmpeg Bink movies, the crash reporter, the mission and
    UI editors. The user chose the crash reporter alone (2026-12-18), as a
    crash bundle on every platform: *spec `CRASH-BUNDLE.md`*. FFmpeg movies
    are declined (the data build's MPEG-1 already plays on every target);
    the editors (about 47,000 lines on their Vulkan renderer) are deferred.

20. **The remaster's graphics options on our renderers** (S to M each),
    chosen by the user (2026-12-18) in two groups. Group 1, the cheap one:
    anisotropic filtering and mip bias, brightness and gamma, the weapon
    visuals (missile trails and models, procedural beams), lit particles,
    and an assessment of the upscaled movies. Group 2: baked terrain
    shadows and ground AO, impact decals, shoreline, sky, valley fog. Not
    `SunAxisFix` or `SunElevationFix` (they change every map, the user's
    call), nor anything needing compute shaders, ray tracing or HDR.
    *Status: group 1 in `GRAPHICS-OPTIONS.md`, group 2 in
    `GRAPHICS-TERRAIN.md` (baked shadows and AO: #328; sky dome: #332; valley fog: #334; shoreline: #335; impact decals); one options table
    (`render_options.h`) for both groups, under the remaster's keys.*

### Suggested order

C++17, the mod format, SDL3, the tests, glm (in
parallel, as a long tail), the file splits, then features. The mod format
and C++17 pay off soonest; glm needs the most care.

### Rejected

- **Rebase onto the remaster**: Vulkan only, no Android or Pi build, and its
  renderer's requirements exceed the Pi and probably the Quest 2. A Quest 3
  route would need a `vulkaninfo` check against `vk_device_profile.h` and a
  flat Android build of their Potato preset timed on the headset first.
- **Mirror their code file by file**: their rate of change outruns it.

## Verification

- Every step: `scripts/check.sh`, the four CI configurations, smoke missions.
- Library and math swaps: the bench's game-state checksum unchanged over a
  fixed run on GL and GLES (`-bench`, mc2_01 and mc2_19).
- Mod format: Omnitech and a stock mission load through `mod.json`; one of
  their data-only mods loads and plays.
- Saves: a stock save loads in both games (needs a Windows run of theirs).
- Quest: the Android build and a headset bench after SDL3 and glm.

## Open questions

- ~~Does our save format still match stock?~~ Yes, plus deliberate
  extensions (item 6, `SAVE-COMPAT.md`).
- Does the Quest NDK's libc++ cover the C++23 features their code uses?
- Licences of their new files (`LICENSES.md`, `THIRD_PARTY_NOTICES.md`):
  first case is #232 (item 14).
- Fused multiply-add on arm64 (item 10, before G3).
- The four rules questions on #231 (item 16).
