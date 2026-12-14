# Remaster test inventory (alignment step 12)

Step 12 of `REMASTER-ALIGNMENT.md` (on `vk-backport`): take the doctest
cases of mc2-vulkan-remastered wherever the code under test matches ours.
Snapshot: remaster `c5bc87466`, our `pi-port` at `7380de67` (2026-12-13).

## The whole suite

`tests/unit/` there holds 398 test files with 3,421 `TEST_CASE`s (plus 13
editor test files and 3 VFX-oracle files, all remaster-only). Sorted by the
repository headers each file includes:

| Group | Files | Cases | What it is |
|---|---|---|---|
| Only remaster-only headers | 303 | 2,492 | Vulkan, render passes, gate tables, vfs, extracted pure-logic headers (`game_rules.h`, `heat_model.h`, `battle_value`...), editor, telemetry, ImGui |
| Remaster-only and shared headers | 64 | 846 | Classified case by case below |
| Only shared headers | 7 | 30 | Classified case by case below |
| No repository headers | 17 | 47 | Source pins (read a `.cpp` and check its text) and self-contained models; classified below |

The 303 files that test only remaster-only headers are **not here**: the
code they test does not exist in our tree. The pure-logic headers among them
come over with step 14 ("adopt their pure-logic headers as they are"), and
their tests should come with them.

The rest (about 750 cases) were read case by case against our sources in
three areas. Per-case tables with reasons, written by reading both
implementations (verdicts are the reader's; a case is checked again when it
is ported): `remaster-tests/files.md`, `engine.md`, `game.md`.

| Area | Cases | Port | Already ours | Bug in ours | Differs | Not here / unlinkable |
|---|---|---|---|---|---|---|
| File formats and IO | 225 | 29 | 16 | 20 | 26 | 134 |
| ABL, math, Stuff, MLR, gosFX | 245 | 15 | 8 | 14 | 14 | 194 |
| Game logic, saves, UI | 284 | 2 | 0 | 25 | 19 | 238 |

"Bug in ours": the case tests a fix the remaster made to code we share, and
our code still has the bug. Each is a failing test waiting for a fix.

## Ported: file formats (PR #220)

| Ours | From theirs | Cases |
|---|---|---|
| `test_pqueue_contract.cpp`, `golden/pqueue_golden.h` | `test_pqueue_contract.cpp` HP1 to HP7, H18, HP6 goldens | 9 |
| `test_file_family.cpp` | `test_file_family_contract.cpp` FC1 to FC5, FC8, line capacity; two RAM cases of `test_file_inifile.cpp`; `test_fit_number.cpp` | 14 |
| `test_file_hardening.cpp` | `test_file_inifile.cpp` (RAM seek, negative packet, RAM read bounds); FC6, FC7 | 5 |
| `test_csvfile.cpp` | too-small buffer; last row | 2 |
| `test_fst_roundtrip.cpp` | legacy keys, multi-entry, teardown, implausible size; spelling (after `test_path_permutations.cpp`, `test_fst_backslash.cpp`) | 5 |

Fixed in our code, each with its test first:

| Fix | Remaster commit |
|---|---|
| `CSVFile::countRows` counted every row but the last, so every CSV lost its last record (a stock change: approved by the user) | 8d83b3bb0 |
| `File::readLine` on a RAM image swallowed an LF file's blank lines (disk kept them) | f4114cd19, 8e9de8563 |
| `File::seek` SEEK_CUR on a RAM image moved from a global shared by every file | 3b8fa9ae4 |
| `File::read(pos, ...)` on a RAM image read past the image; a value cut by the end read as a partial value | a770b3298 |
| `PacketFile` read `seekTable[-n]` for a negative packet index (also fixed by #211; its version kept) | 7102e4824 |
| `PacketFile` sized its seek table from an unchecked header (a 16-byte file asked for 2 GB; also fixed by #211; its version kept) | b2c53f243 |
| `File::close` kept its parent, so a child closed after its parent was destroyed touched freed memory | b2c53f243 |
| An FST entry claiming over 1 GiB was allocated, and on failure opened with no image | abbc6afc8 |
| `fileExists` and `FastFileFind` missed a data file's own spelling (backslashes, upper case) on Linux, and a mixed-case FST entry was unreachable | 261297676 |

## Ported: engine (Stuff, gosFX, GameOS helpers, ABL)

`mc2_tests` now links Stuff's `memorystream`, `registeredclass`, `mstring`,
`scalar` and `style`, and gosFX's `fcurve`; the shim's GameOS heap push and
pop are no-ops and it defines `gosFX::Heap`.

| Ours | From theirs | Cases |
|---|---|---|
| `test_memorystream.cpp` | `test_memorystream.cpp` (not the `std::vector` holder cases) | 5 |
| `test_cast_census.cpp` | `test_cast_census.cpp` MString hash, WORD truncation | 2 |
| `test_fcurve.cpp` | `test_vfx_frozen_clouds.cpp` empty and pre-first-key curves | 1 |
| `test_platform_str.cpp` | `test_platform_portability.cpp` S_strcmp / S_strncmp | 1 |
| `test_image_bmp.cpp` | `test_texture_decode.cpp` loadBMP dimensions | 1 |
| `test_abl_concat.cpp` | `test_abl_concat.cpp` exact fill, one byte, empty item, self-append | 4 |
| `test_abl_longline.cpp` | `test_abl_magic_compat.cpp` source line past 2048 bytes | 1 |

Fixed in our code, each test red first (the hash under UBSan):

| Fix | Remaster commit |
|---|---|
| `MString` hash read its text through an int cast, a whole word past short text, and shifted by 32 or more (same hash values now) | 248e1ac7e |
| `ComplexCurve` loaded and evaluated key -1 when empty, and before its first key | eacb1e922 |
| `S_strcmp` / `S_strncmp` returned 0 for every s1 < s2 (no caller yet) | 778d8d291 |
| `Image::loadBMP` sized its loops from an unchecked width and height (0 looped for ever); it also caps the pixel count at 2^26, so the size fits a 32-bit `long` | c627aab81 |

The two memory-stream cases that failed on the old code pin fixes #211
brought over without tests (12a2a843c, f8b556bd1). The long-line case passes
unchanged: our scanner refills its line buffer mid-token, so the remaster's
limit change (d378993d7) is not needed.

Not ported from the engine table, with reasons: `double2long` is file-local
in two `.cpp` files (it already uses `memcpy`); the well-formed ABL builtin is
covered by `test_ablscan.cpp`'s `fuzzoptional` case; the multipass mesh and
debris cloud round trips need MLR and most of gosFX linked (#211 fixed the
`Load` / `Save` slip, f31aafb50); the `Event` copy case is written against
`glm::mat4` and #211 fixed it (573beb1f4).

## Ported: game crash fixes

`mc2_tests` now links `code/logisticsmissioninfo.cpp` and `mclib/cident.cpp`;
the shim gains the resource-string call and the two game globals the campaign
class reads (`missionName`, `MPlayer`).

| Ours | From theirs | Cases |
|---|---|---|
| `test_logistics_mission_info.cpp` | `test_logistics_mission_info_guards.cpp` (not the campaign-results case) | 3 |
| `test_cident.cpp` | `test_file_inifile.cpp` short paths append a longer extension once | 1 |

Fixed in our code. The first two were red first (a crash; ASan); the others
are in classes that need the whole game linked, so they have no test here.

| Fix | Remaster commit |
|---|---|
| A campaign file with `GroupCount` 0 (or no name, when `STOP` carries on) was accepted, and every accessor indexed the empty `groups`; so did they once a campaign was finished. `init` refuses it, `currentGroup()` guards the accessors | d364cceb0 |
| `FullPathFileName::init` read before its buffer for a name shorter than the extension | 3b8fa9ae4 |
| `getStatusRating` (mech, vehicle) with no pilot | 3c6e11f6d |
| `setTargetPriority` index from ABL unchecked | ca68afb4c |
| `Radio::init` registered past `MAX_RADIOS` | 95ef16a6e |
| `TeamSensorSystem::removeSensor` with a sensor not in the team (index -1 or stale) | e7efdb562 |
| `ControlGui::inRegion` before the HUD is set up or after teardown | a41a26bc7 |
| `Gate` saved and loaded `closestObject`, a mover's address | 06f0d7211 |

Already fixed here: `calcBestTarget`'s divide by a zero threat (#211). The
remaster's later change, ranking a zero-threat target last (7a3db8566),
changes which target the AI picks and is listed below.

## Ported: the last crash fixes

The tests here compile one production function, cut from its file by
`mc2_source_slice` (`tests/unit/CMakeLists.txt`, after the remaster's source
slices), against stubs of what it calls, so legacy game code is tested
without linking the game. The slice is cut at build time, when its file changes; a marker that moves fails the build.

| Ours | From theirs | Cases |
|---|---|---|
| `test_slice_explosion.cpp` (slice of `objmgr.cpp`) | `test_combat_retirement_seam.cpp` rejected explosion types | 2 |
| `test_slice_letterbox.cpp` (slice of `camera.cpp`) | none (their fix came with no test of it) | 2 |
| `test_slice_radio.cpp` (slice of `gamesound.cpp`) | `test_radio_playback.cpp` | 2 |
| `test_globalmap_limits.cpp` | `test_globalmap_limits.cpp` (header and area cases, at our limits) | 3 |

Fixed in our code, each red first except the map limits (pure logic, written
with the header):

| Fix | Remaster commit |
|---|---|
| `createExplosion` recycled a carnage slot (putting out what burned there) before it turned down an effect with no type or a type that is neither an explosion nor a fire | 7d82975b1 |
| A movie whose outro ended before the first letterbox update stayed in movie mode for good | ffd214382 (camera part) |
| A radio message with no opening static played its first fragment twice | e1c2a4d27 |
| `GlobalMap::init` checked the header's counts for sign only: a map over 10,000 areas overran `mover.cpp`'s per-area scratch, and door tables could be sized from any count. `globalmap_limits.h` refuses each count past the stock limits; the door tables are bounded by the map's own area and door counts | 16704d09d |
| The map builder's area cap was a `gosASSERT` at the end; it is now checked as each area is numbered (no test of its own: the builder needs `move.cpp` linked) | 7fd253df3 |

Their limits are larger (3,072 cells, 30,000 areas, with a vector for the
mover's scratch) for maps of their own. Ours stay at the stock limits: a
scan of the global map headers in every mission pak on the WSL machine (274
missions, 3,181 pak files: stock, Omnitech, MC2X, Dark Gray, the campaigns)
found at most 540 x 540 cells, 1,099 areas and 1,587 doors, and no map the
checks refuse. The rest of 16704d09d (a refused first map returns its layout
size so the second is read from the right packet) does not apply: our loader
stops at the first refused map.

## Ported: the gameplay fixes

Bugs that change stock play, fixed with the user's approval (2026-12-14),
each test red first. Mostly source slices, as above.

| Ours | From theirs | Cases |
|---|---|---|
| `test_slice_mechclass.cpp` (part of `mech.cpp`'s `loadGameSystem`) | `test_carbon_correctness.cpp` | 2 |
| `test_slice_pathexists.cpp` (slices of `move.cpp`) | `test_globalmap_init_refusal.cpp` packed reachability, plus our per-team tables and their clearing | 7 |
| `test_slice_objective.cpp` (four slices of `objective.cpp`) | `test_authored_movement_fixture.cpp` objective protection; none for the flags or the capture-or-destroy conditions | 9 |
| `test_slice_target.cpp` (slice of `ablmc2.cpp`) | none | 3 |
| `test_slice_capture.cpp` (slice of `gvehicl.cpp`) | `test_authored_movement_fixture.cpp` vehicle capture | 4 |
| `test_ablscan.cpp`, one case | `test_authored_order_seam.cpp` binary array assignment | 1 |
| `test_logistics_mission_info.cpp`, two cases | `test_logistics_mission_info_guards.cpp` campaign results | 2 |

| Fix | Remaster commit |
|---|---|
| The medium weight limit was read from `MaxHeavyMech`, so 55 to 74 t mechs were medium and none heavy (kill experience and statistics). Every `gamesys.fit` on the WSL machine (stock, Omnitech, MC2X, the Magic tweaks) has `MaxMediumMech = 55.0` | 2f7fa6e9a |
| `getPathExists` returned the reachability bits unshifted, so units chose goal cells in areas they cannot reach for three areas in four | 0d444e1ce |
| A "destroy this unit" failure condition protecting one of the team's own units failed the objective at mission start; as a failure condition it now waits for the unit to be destroyed (`FailureStatus`) | ffd214382 (objective part) |
| `StatusChangedSuccess` / `StatusChangedFailed` cleared the flag whatever the outcome, so a script lost one of the two | 3652dd0c8 (objective part) |
| "Capture or destroy this unit" and "capture or destroy this structure" had the same flaw as failure conditions ("defend the base"): something the objective's team held from mission start counted as captured at once. As failure conditions, captured now means taken from whoever held it at mission start (kept in saves as `StartTeamID`) | not in the remaster (same pattern as ffd214382) |
| `calcBestTarget` ranked an enemy with no threat (no weapons left) first; it is last | 7a3db8566 |
| A unit closing in to capture a vehicle crushed it | ffd214382 (vehicle part) |
| ABL assignment of integer and real arrays stopped at the first zero byte (alariq's 2017 string fix applied to every array); only text ends at a zero now | dd56665c4 (array part) |
| The salvage and pilot review screens followed a guessed previous mission's flags instead of the mission just completed | af81230e8 |

Kept as shipped instead (the user's decision): the enemy difficulty
modifier (58ea0c56a), listed in `PROGRESS.md`.

## Not taken, with reasons

- **Differs on purpose.** Ours `STOP`s or asserts where theirs logs and
  refuses (long FIT block ids, malformed block headers, oversized resource
  strings); our mod layering (`gos_mods`, `mod_layers`) is not their
  `InitModSearchPaths` / vfs; their CSV RAM cache, sparse packet sizing,
  ABLFile capacity API and `std::vector` stream holders do not exist here.
- **FIT strings.** An unterminated FIT string is `SYNTAX_ERROR` there; ours
  returns what it read, which mod text relies on. A string whose opening
  quote ends its line loses its leading line break there; ours keeps it
  (display text). Left as they are.
- **Already covered.** `loadTGATexture`'s bounds: our `tgaTextureFits`
  refuses the lying headers; the null-file and negative-size cases cannot be
  reached from our two callers. ABL `concat`: `str_bounded` and
  `test_str_bounded.cpp`. OH7's differential: `test_pqueue.cpp`.

## Open: bugs found, not fixed here

Each needs a decision or a larger link than this PR's, so they are listed for
follow-up rather than fixed in passing.

Change stock gameplay (the user's call): #211 fixed three; the gameplay
batch above fixed seven more, and a protected-unit objective found with
them, and the capture-or-destroy failure conditions (#266); the enemy
difficulty modifier is kept as shipped. None open.

Crashes and memory errors on unusual data (no gameplay change). Fixed since:
the Stuff stream bugs, the multipass mesh `Load`, the `Event` copy and the
sensor pool (#211); `MString`, `ComplexCurve`, `loadBMP` and `S_strcmp`
(the engine batch); the game crash fixes and the last crash fixes above. Still open:

- None: the last five were fixed with the batch above.
