# Aligning with the Vulkan remaster (keeping the GL path)

Status: in progress; the table below is the summary (updated 2026-12-14). Written 2026-12-13 from a read of
`ThranduilsRing/mc2-vulkan-remastered` at `c5bc87466` (checked out as
`../mc2-vulkan-remastered`) against `pi-port`.

## Where it stands (2026-12-14)

| Item | State | PRs |
|---|---|---|
| 0 Decisions | made | |
| Back-ported crash, data and leak fixes | landed | #211 |
| 4 Mod format | landed | #213 |
| 5 Campaign import | landed | #216 |
| 6 Saves | landed (docs) | #214 |
| 7 Settings | landed (docs) | #215 |
| 8 C++ standard | C++20 landed; C++23 not started | #212, #217 |
| 9 SDL3 | landed; build tidy-up open; hardware checks not run | #219; #234 |
| 10 Stuff to glm | not started | |
| 11 Modernisations | ratchet, gates, logging landed; heap slices 1-2 landed, 3 open, 4 in progress, 5-6 to do | #218, #221, #222, #223, #228; #229 |
| 12 Tests | inventory, file-format and engine batches landed; crash batch open; one more crash batch and 8 gameplay decisions left | #220, #225; #233 |
| 13 File splits | not started | |
| 14 Pure-logic headers | open, licence to confirm | #232 |
| 15 30 Hz tick | not started | |
| 16 Battle Value, rules, Magic AI | Magic AI landed; spec waits on 4 decisions; mech-bay Battle Value open | #230; #231, #235 |
| 17 ImGui | not started | |
| 18 KTX2 and glTF | not started | |
| 19 Movies, crash reporter, editors | not started | |

Related, not a numbered item: one Quest app for stock, Omnitech and MC2X, with a
MODS picker and saves per mod (#224, open; SDL3 run on the headset, some Quest
checks left).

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
   (`HARDWARE-TESTS.md`). The SDL3 build has since run on the Quest from
   #224's branch: four headset runs passed at the same frame rate as SDL2.
   To do: the build tidy-up, #234 (one CI setup step, one set of version
   pins, no repeated links); the remaining hardware checks in
   `HARDWARE-TESTS.md` under "SDL3 (#219)"; on X11 the window may open at a
   different size than with SDL2.
10. **Stuff to glm** (L): they have 4,416 `glm::` uses and 1,769 `Stuff::`
    left. One module at a time, with the bench's game-state checksum proving
    each step changes nothing. Watch matrix layout and handedness.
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
    - The heap (plan: `HEAP-TO-CRT.md`): slice 1, the dead free-list
      allocator removed, landed (#223); slice 2, `UserHeap` straight to the
      C runtime, landed (#228). Slice 3, `HeapManager` on `calloc`, is open
      (#229), reviewed, with its blocks kept page-rounded because
      `BitFlag` / `ByteFlag` can touch one byte past their map. A session
      is removing those two classes, which are dead; after that the
      rounding can go. Slice 4 is in progress; slices 5 and 6 (with two
      old leaks recorded in `HEAP-TO-CRT.md`) are still to do.
12. **Tests** (M, ongoing): take their doctest cases (about 3,000) wherever
    the code under test matches ours.
    *Status:* the inventory (`planning/REMASTER-TESTS.md`) and the
    file-format batch landed (#220), with the CSV last-row fix (every CSV
    used to lose its last row; approved 2026-12-13). The engine batch
    landed (#225). The game crash batch is open (#233): campaign files with
    no groups, short file names, radio, sensor, HUD and gate-save guards;
    no stock gameplay change. To do:
    - one more crash batch, no decision needed: a carnage slot reused
      before its type is checked, movie mode stuck after an early outro, a
      radio cue played twice, `GlobalMap::init` header bounds, the
      `calcAreas` cap;
    - eight stock-gameplay bugs that need a decision: the medium weight
      class read from `MaxHeavyMech`, the enemy difficulty modifier never
      applied, capturing a vehicle runs it over, `getPathExists` bits
      unshifted, ABL arrays stop copying at a zero byte, objective
      status-changed flags lose an outcome, campaign results read a guessed
      previous mission's salvage and promotion flags, `calcBestTarget`
      ranks a zero-threat defender first.
    Many of the remaining remaster tests come with item 14.

### C. Code layout (after B)

13. **Split our big game files along their boundaries** at the pinned
    snapshot (`ablmc2`, `controlgui`, `gvehicl`, `group`, `mover`), so their
    fixes apply file for file (M). Our additions (multiplayer, VR, MC2X and
    Omnitech support) move with the code they sit in.
14. **Adopt their pure-logic headers as they are** (S each): `game_rules`,
    `heat_model`, `economy_rules`, `battle_value`, `difficulty_estimate` and
    others. Check each file's licence first.
    *Status: open, #232.* `game_rules`, `heat_model`, `economy_rules`,
    `battle_value` (and tiers), `difficulty_estimate`, `dropweight_rules`,
    `attack_goal_rules`, copied byte for byte with 71 of their test cases;
    nothing in the game calls them yet (details: `REMASTER-HEADERS.md` on
    that branch). To decide: the files carry no licence marking and were
    treated as MIT under their `LICENSES.md`. Item 16 must define the two
    functions `game_rules.h` declares that only the remaster defines.

### D. Features that fit the GL path

15. **Fixed 30 Hz simulation tick** with 0.25x to 4x speed (M). We already
    have a fixed step for `-bench`, the VR path worker and multiplayer's
    game step; all three must keep working on it.
16. **Battle Value, the game-rules dialog, the Magic AI mod** (S to M; need
    items 4 and 14).
    *Status: the Magic AI mod landed (#230): it runs with
    `-mod magic-brain-1.45` through `tdebugstring` and
    `scripts/magic_brain_compat.py`. Battle Value in the mech bay
    (ESTIMATED DIFFICULTY) is open (#235), being reworked after review. The
    spec for Battle Value, the rules and the dialog (#231, `GAME-RULES.md`)
    waits on four decisions: may campaign saves gain a `[GameRules]` block
    when a rule is not stock; may a mod's rules file change rule defaults;
    do new campaigns keep stock rules (theirs turn the Magic AI on); which
    rules go live first.*
17. **ImGui overlays** (M): options window, mod and campaign picker; ImGui
    has a GL3/GLES3 backend.
18. **KTX2 textures and glTF models** from their content cooker (M to L).
    Their textures are BC-compressed: desktop GL can use them, GLES on the
    Pi and Quest cannot, so mobile needs ASTC or ETC2 cooked separately.
19. Lower priority: FFmpeg Bink movies, the crash reporter, the mission and
    UI editors.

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
- The four rules questions on #231 (item 16) and the eight stock-gameplay
  bugs from item 12.
