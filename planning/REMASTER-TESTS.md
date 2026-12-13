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

## Ported (this PR)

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
| `CSVFile::countRows` counted every row but the last, so every CSV lost its last record | 8d83b3bb0 |
| `File::readLine` on a RAM image swallowed an LF file's blank lines (disk kept them) | f4114cd19, 8e9de8563 |
| `File::seek` SEEK_CUR on a RAM image moved from a global shared by every file | 3b8fa9ae4 |
| `File::read(pos, ...)` on a RAM image read past the image; a value cut by the end read as a partial value | a770b3298 |
| `PacketFile` read `seekTable[-n]` for a negative packet index | 7102e4824 |
| `PacketFile` sized its seek table from an unchecked header (a 16-byte file asked for 2 GB) | b2c53f243 |
| `File::close` kept its parent, so a child closed after its parent was destroyed touched freed memory | b2c53f243 |
| An FST entry claiming over 1 GiB was allocated, and on failure opened with no image | abbc6afc8 |
| `fileExists` and `FastFileFind` missed a data file's own spelling (backslashes, upper case) on Linux, and a mixed-case FST entry was unreachable | 261297676 |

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

Change stock gameplay (the user's call):

- `getTotalEffectiveness` uses arm armour for the leg term (`mech.cpp`,
  2f7fa6e9a), plus two typos from the same commit (`crashYieldTime`, the
  medium class weight read from "MaxHeavyMech").
- Enemy difficulty modifier never applied: both branches test `==`
  (`mover.cpp`, 58ea0c56a).
- A unit ordered to capture a vehicle runs it over (`gvehicl.cpp`,
  ffd214382).
- `GlobalMap::propogateCost` passes a door id to `PriorityQueue::change`,
  which takes a heap index (`move.cpp`, f00894207); `getPathExists` returns
  the reachability bits unshifted, so it never equals the values `mover.cpp`
  compares with (0d444e1ce).
- ABL array assignment copies with `strnlen`, so integer and real arrays stop
  at the first zero byte (`ablxstmt.cpp`, dd56665c4).
- Objective `StatusChangedSuccess` / `StatusChangedFailed` clear the flag
  whatever the status, so one outcome is lost (3652dd0c8).
- Campaign results read the salvage and promotion flags of a guessed previous
  mission (af81230e8).

Crashes and memory errors on unusual data (no gameplay change):

- Stuff: `MemoryStream::ReadBytes` bound sits under `_ARMOR` (12a2a843c);
  `DynamicMemoryStream::WriteBytes(DWORD)` does not override the `size_t`
  virtual on 64-bit, so writes through the base never grow the buffer
  (f8b556bd1); `MString` hash puns and shifts past 31 bits (248e1ac7e).
  Needs `mclib/stuff` in the test link.
- gosFX / MLR: `ComplexCurve` indexes key -1 when empty (eacb1e922);
  `MLR_I_MT_PMesh` stream constructor calls `Save` for `Load` (f31aafb50);
  `Event` copy constructor drops `m_localToParent` (573beb1f4).
- Game: null pilot in `getStatusRating` (3c6e11f6d); `setTargetPriority`
  index unchecked (ca68afb4c); `Radio::init` registry bound (95ef16a6e);
  divide by a zero threat in `calcBestTarget` (7a3db8566); sensor pool free
  list and `removeSensor(-1)` (ac1fab528, e7efdb562); `ControlGui::inRegion`
  null checks (a41a26bc7); `Gate` saves and restores a live pointer
  (06f0d7211); carnage slot recycled before the type check (7d82975b1);
  movie mode stuck when the outro ends before the first letterbox update
  (ffd214382); radio cue played twice without opening static (e1c2a4d27);
  campaign with no groups (d364cceb0); `GlobalMap::init` header bounds
  (16704d09d); `calcAreas` cap under `gosASSERT` only (7fd253df3).
- Engine: ABL source lines over 2,048 bytes (d378993d7);
  `Image::loadBMP` dimensions (c627aab81); `S_strcmp` order (778d8d291,
  no caller); `FullPathFileName::init` with a name shorter than its
  extension (3b8fa9ae4).
