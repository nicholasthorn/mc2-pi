# The engine heap: to the C runtime allocator and standard containers

Step 11 of `REMASTER-ALIGNMENT.md`, fourth item. The Vulkan remaster removed the
2001 heap layer (`mclib/heap.*`, the per-class `operator new`, the named heaps)
and allocates with the C runtime. This is our path to the same place, one safe
slice at a time, behind the existing API, so each slice is a small PR that CI's
sanitized smoke and the Quest build can judge on its own.

**Status: all six slices landed** (#223, #228, #229, #239, #240, #243,
#244, #245; the last three on 2026-12-14). A follow-up (branch
`heap-leak-fixes`) frees the blocks that leaked when their heap went and
removes `HeapManager`, so nothing of the 2001 heap layer is left but
`heap.h`, kept for what it includes. What is left for later is under
"After the slices" and in `REMASTER-ALIGNMENT.md` step 11. "Where we are" below is the state before
slice 1.

## Where we are (before slice 1)

- `heap.h` defines `USE_GOS_HEAP` under `LINUX_BUILD`, which every build
  defines (Windows too). So `UserHeap::Malloc` / `Free` already go to
  `gos_Malloc` / `gos_Free`, which are the C runtime's `malloc` / `free`
  (`GameOS/gameos/gameos.cpp`), with the GameOS heap pushed and popped around
  the call.
- The original allocator in `heap.cpp`, a free list over `VirtualAlloc`'d
  blocks, was compiled only without `USE_GOS_HEAP`: about 1,400 dead lines.
- `HeapManager` (not `UserHeap`) is still live. `MapData`, `gos_VERTEXManager`,
  `gos_RenderShapeManager`, the crater manager and `flagHeap` take one
  zero-filled block from it and carve it themselves.
- Destroying a `UserHeap` (`gos_DestroyMemoryHeap`) frees the heap record, not
  the blocks allocated from it. Those blocks leak, as they did when the
  heaps were made.
- Counts: about 520 `Heap->Malloc` / `Free` call sites, including:

  | Heap | Call sites |
  |---|---|
  | `systemHeap` | 225 |
  | `tglHeap` | 59 |
  | `objectCache` | 35 |
  | `appearanceHeap` | 31 |
  | `terrainHeap` | 30 |
  | `missionHeap` | 26 |

  There are also 49 classes with their own `operator new` / `delete` onto a named heap.
- The heap sizes in `system.cfg` are read in `mechcmd2.cpp`,
  `logmain.cpp` (not built) and `mclib/soundsys.cpp`.

## What the remaster did

All landed on 2025-10-19 in its history, pinned at c5bc87466:

- 852dcc7fb, 00e25c8ff, 86cb67210:
  - removed the per-class operators, `HeapManager`, `HeapList` and `MemoryBlock`;
  - made `UserHeap` a compatibility shim whose `Malloc` is `std::malloc`.
- 254306b2c, d79cd4349, c8983678e: turned `systemHeap->Malloc/Free` into
  `std::malloc/free` and deleted the named heaps.
- Follow-ups: bebfecfea, 4d308b1a9.
- The `HeapManager` users that relied on zero-filled blocks became `calloc`.
- The `system.cfg` sizes are still read, and no longer used.

## Slices

Each slice is one PR. Each keeps the API until its last call site is gone, and
each runs CI's sanitized smoke and the multiplayer battle.

1. **Remove the dead allocator** (#223). Resolve `USE_GOS_HEAP` as
   defined in `heap.cpp` / `heap.h` and drop the define. No code that runs
   changes.
2. **`UserHeap` straight to the C runtime** (#228).
   - `Malloc` / `Free` / `calloc` call `std::malloc` / `free` / `calloc`, without the GameOS heap push and pop.
   - `heapReady`, `totalCoreLeft` and `coreLeft` keep their answers.
   - Nothing is lost: `gos_Malloc` keeps no per-heap statistics (its
    accounting is commented out in `GameOS/gameos/gameos.cpp`).
   - `calloc` was `malloc` plus `memset` with no null check; `std::calloc`
     returns null instead of writing through it.
   - No unit test: the tests never link `heap.cpp`. The test shim
     (`tests/unit/heap_shim.cpp`) is close but not the same: it ignores
     `heapReady` and turns `Malloc(0)` into a 1-byte block.
   - Left as they were: `calloc` does not check `heapReady` (so a not-ready
     heap's `calloc` block leaks at `Free`), and `Free` on a destroyed heap
     does not free. Both go with the named heaps in slice 5.
3. **`HeapManager` on `calloc`** (stacked on slice 2). `MapData`,
   `gos_VERTEXManager`, `gos_RenderShapeManager`, craters and `flagHeap` all
   reach their block through `HeapManager`'s four calls, so the change is made
   there once and the users are untouched:
   - `createHeap` records the size, as the old address-space reservation did.
   - `commitHeap` takes one zero-filled `calloc` block of the exact size,
     with the same error codes.
   - `destroy` frees it, where `VirtualFree(MEM_RELEASE)` did before, so no
     block lives longer or shorter than it did.
   - `decommitHeap` is removed: it had no callers, and passed a size to
     `VirtualFree` as an address.
   - A block is no longer rounded up to whole pages, so an overrun the page
     slack used to hide now reaches the next heap block (and ASan). The pools
     and `MapData` check their bounds, and craters stay inside theirs.
   - `BitFlag` and `ByteFlag` tested `c > columns`, so `c == columns` read
     one past the row (and the end, on the last row); now `c >= columns`.
     No gameplay changes: nothing makes either class. Their only users
     (`VisibleBits`, `SeenBits`) are null globals read in dead code
     (`USE_OLD_LOS`, `#if 0`, a commented-out block). Their `setGroup` run
     check (`r*c + length`) was still wrong, and left: #238 then deleted
     both classes, the two globals and the dead code that named them.
   - No unit test: the tests never link `heap.cpp`. The sanitized smoke is
     the check. The class itself goes with the named heaps in slice 5.
4. **Per-class `operator new` / `delete`.** Remove them class by class. A
   class with a vtable built in heap memory keeps placement `new`
   (`testing-conventions.md`). This is the step where ASan sees the most
   change; one directory per PR. 48 classes in two directories (the "49"
   above was a rough count); nothing in `gui/` or the live GameOS code.
   - **`mclib/`, 23 classes** (branch `heap-slice4-mclib`):
     - `systemHeap`: `File`, `MasterComponent`, `GameDebugWindow`,
       `MissionMap`, `MovePath`, `GlobalMap`, `MoveMap`;
     - `tglHeap`: `TG_TypeNode` (and so `TG_TypeShape`), `TG_Shape`,
       `TG_TypeMultiShape`, `TG_MultiShape`, `TG_AnimateShape`;
     - `appearanceHeap`: `Appearance` (and every appearance subclass),
       `AppearanceType`;
     - `terrainHeap`: `MapData`;
     - the ABL callbacks (onto the ABL heaps): `UserFile`, `ABLModule`,
       `ABLFile`, `WatchManager`, `BreakPointManager`, `Debugger`;
     - already the C runtime, removed for the same end state: `FastFile`
       (`malloc`), `GameLog` (`gos_Malloc`).

     Every `new` of these classes is paired with a `delete`. Two allocate
     by hand and stay as they are until slice 5: `TG_Shape` (heap block plus
     placement `new`, because it has a vtable; freed with
     `tglHeap->Free` in `TG_MultiShape::destroy`) and the `UserFile` table
     (`ABLSystemMallocCallback` / `ABLSystemFreeCallback`). The global
     `operator new` / `delete` (`GameOS/gameos/gameos.cpp`) are `malloc` /
     `free`, as `UserHeap` is since slice 2, so no block changes
     allocator family. Two behaviours change, both harmless: a
     `new Appearance` (or `AppearanceType`) with no ready appearance heap
     now succeeds instead of returning null, and a `delete` after its heap
     is gone frees the block instead of leaking it. `[MEM] peak resident`
     (WSL, llvmpipe, desktop GL, 3000 frames): mc2_01 273 MB, mc2_03 294 MB,
     mc2_19 295 MB before; 273, 294 and 296 MB after.
   - **`code/`, 25 classes** (branch `heap-slice4-code`, PR #240):
     `systemHeap` (`ArtilleryChunk`,
     `Commander`, `WeaponFireChunk`, `WeaponHitChunk`, `MoverGroup`,
     `MovePathManager`, `MoveChunk`, `StatusChunk`, `WorldChunk`,
     `MultiPlayer`, `GameObjectManager`, `TacticalOrder`,
     `TriggerAreaManager`, `CollisionSystem`), `missionHeap` (`ContactInfo`, `SensorSystem`,
     `TeamSensorSystem`, `SensorSystemManager`, `GoalObject`, `GoalManager`,
     `TargetPriorityList`, `MechWarrior`), `objectCache` (`GameObject`),
     `objectTypeCache` (`ObjectType`), `collisionHeap` (`CollisionGrid`)
     and `radioHeap` (`Radio`).
     - `Radio::operator new` also cleared the radio list and made
       `radioHeap` on first use. That set-up is now `Radio::setupList`, called
       by the constructor. `radioHeap` stays, because `radio.cpp` still
       mallocs its messages from it until slice 5.
     - `ObjectType` keeps its `operator delete`, now forwarding to
       `::operator delete`. Its guard reads `inUse()` after the destructor
       ran and does not free a type still in use; the remaster keeps it
       the same way.
     - `CollisionGrid`'s `new` returned null when the collision heap was
       not ready. It is only made after that heap, in
       `CollisionSystem::init`, so nothing relied on that.
     - Radios are still never deleted: shutdown drops the list and the
       heap, as before ("Decided for us").
     - `[MEM] peak resident`: mc2_01 272 MB, mc2_03 294 MB, mc2_19 283 MB.
       mc2_19 varies between runs of one binary: the `mclib/` build gave
       both 296 and 283 MB.
   - Not in this slice: the `Stuff::MemoryBlock` pools behind the `Stuff`
     containers and `MLRIndexedPolyMesh` (not a named heap; removed later,
     on branch `heap-memoryblock`, as the remaster did), and the unused
     GameOS networking headers (`gungamelist.h` and others, plain `malloc`).
   - The ratchet's LG03 skips `operator new` / `delete` lines, so this
     slice does not move it.
5. **Call sites.** `systemHeap->Malloc/Free` becomes `malloc/free`, or a
   standard container where the block is an array that is grown or copied by
   hand. Then the named heaps go. One directory per PR, `mclib/` first, `code/`
   last.
   - **`mclib/`** (#243, branch `heap-slice5-mclib`):
     - About 300 `Malloc` / `Free` / `calloc` sites become `malloc` /
       `free` / `calloc`. They were converted mechanically (the heap
       expression dropped, nothing else changed), then read.
     - The heaps only `mclib` made go: terrain, tile and tile RAM, colour
       map and colour map RAM, texture cache and texture string, sound,
       appearance, and the crater shape heap nothing ever made.
     - `TerrainTextures::update` used `tileRAMHeap` as its "not purged yet"
       flag. That is now a bool, `tilesLoaded`.
     - `File::readRAW` loses its heap argument.
     - The LZ buffers are freed whenever the texture manager goes.
     - `AppearanceTypeList::pointerCanBeDeleted` goes (always true, and
       called only in commented-out code), as do the heap sizes
       `AppearanceTypeList::init` and `CraterManager::init` took, and the
       texture-cache and colour-map heap sizes.
     - `TG_Shape` keeps plain `malloc` plus placement `new` and is now
       destroyed through its destructor.
     - cppcheck follows `malloc` where it did not follow `UserHeap::Malloc`.
       `FullPathFileName` and `FloatHelp` now stop on a failed allocation,
       and `EList::CreateElement` no longer reassigns its pointer.
     - No standard containers. The hand-copied blocks (special-area
       footprints, doors, ASE data, texture data) are raw pointer fields
       read in several files, so changing their type is a separate change.
     - `[MEM] peak resident` (mc2_01 / 03 / 19): 261 / 294 / 283 MB.
   - **`code/`, then the classes** (#244, branch `heap-slice5-code`):
     - About 140 sites in `code/` become `malloc` / `free`.
     - The game's heaps go: system, GUI, mission, TinyGeom, the object and
       object type caches, collision, radio and the three ABL heaps.
     - Radio messages no longer carry their heap. A failed noise
       allocation freed the message before reading its first fragment;
       the fragment is now freed first.
     - The ABL callbacks lose their null-heap `Fatal` checks.
     - The TGL pools are torn down on their own guards; they and the
       TinyGeom heap were always made and dropped together. The three
       copies of that teardown are one function, `Mission::destroyTGLPools`.
     - What only the heaps needed goes with them: the heap sizes
       `GameObjectManager::init`, `ObjectTypeManager::init` and
       `Radio::init` took; `HeapManager`'s list link, owner, type and dump;
       four identical ABL callbacks of each kind, now one of each; and the
       three copies of the radio message free, now `freeRadioData`.
     - Then `UserHeap`, `HeapList`, `globalHeapList`, `systemHeap` and
       `TG_Shape::tglHeap` go, and the data tools, the viewer and the test
       shim stop making or faking them.
     - `HeapManager` stays: `MapData`, the vertex and shape pools, craters
       and the bit flags still carve its one `calloc` block. The remaster
       turned those users into plain `calloc`; that is a candidate after
       slice 6, with `Stuff::MemoryBlock`.
     - The teardown leak ends as a rule with the heaps, but no new free was
       added. A block the old code never freed still leaks (for example
       the terrain tables `TerrainTextures::update` drops, and queued radio
       messages at a purge). A `Free` after its heap was destroyed used to
       do nothing and is now a real free; none was found, because every
       heap was deleted and nulled together, so a later `Free` would have
       crashed. Freeing the dropped tables is a follow-up, under ASan.
     - `[MEM] peak resident`: 273 / 294 / 283 MB, as slice 4.
6. **`system.cfg` heap sizes.** Keep reading them, so old configs load, and
   ignore them, as the remaster does.
   - #245 (branch `heap-slice6`):
     - `systemHeapSize`, `guiHeapSize` and `logisticsHeapSize` in
       `system.cfg`, and `soundHeapSize` in the sound file, are read into
       locals that nothing uses. The viewer does the same.
     - The size globals in `mechcmd2.cpp` and their externs go, with the
       terrain heap size and the viewer's and `aseconv`'s TGL sizes.
     - The sizes the engine still passed around (`AppearanceTypeList`,
       `GameObjectManager` / `ObjectTypeManager`, `Radio` and the crater
       manager) went with slice 5's clean-up.
   - **Deferred: stop reading the sizes.** Reading them is not what lets an
     old file load: `FitIniFile` finds a key by name, so a key nobody reads
     is skipped. Each read is followed by a `gosASSERT`, so an `_ARMOR`
     build needs the obsolete keys (as it always did). Dropping the reads,
     the asserts and the `systemHeap` block seek (`code/mechcmd2.cpp`,
     `Viewer/View.cpp`, `mclib/soundsys.cpp`, and `TextureMemSize` in
     `mclib/terrtxm.cpp`) would let new files leave the keys out. Kept for
     now, as planned (decided 2026-12-14).

## After the slices (branch `heap-leak-fixes`)

- **Leaks.** `TerrainTextures::update` frees the load-time tables it drops
  (types, overlays, transitions, their names, mip and mask pixels, detail
  names, base name), and `destroy` the two arrays `update` keeps. The 16x16
  placeholder texture's buffer is freed once uploaded. `purgeSoundSystem`
  frees the playing and queued radio messages, and `Radio::radioList` owns
  the radios through `std::unique_ptr`.
- **`HeapManager` goes.** `MapData`, the vertex and shape pools and the
  crater list each hold their own `calloc` / `malloc` block. A pool whose
  allocation fails now hands out `NULL` (it used to hand out offsets from
  `NULL`). `heap.cpp` and `dheap.h` are deleted; `heap.h` keeps its
  includes and `NO_ERR` for the files that include it.
- **`Stuff::MemoryBlock` goes** (branch `heap-memoryblock`, as the
  remaster's 86cb6721): the `Stuff` links, nodes and sorted chains and
  `MLRIndexedPolyMesh` use the global `operator new`. The unused
  `MatrixStack` and the `ConnectionEngine` heap the pools drew from go
  with it.
- **`GlobalMap` owns its buffers** (branch `heap-containers`, as the
  remaster's 85b6a283): the area map, areas, doors, door infos and links,
  the door build list and the special areas are `std::vector` stores,
  and the raw pointers the game reads stay as views. The editor's build
  pools door infos and links as the pak load does, so `destroy()` has one
  path, and it now allocates `areas_cellsCovered`, `areas_doors` and
  `doors_links`, which it wrote through unallocated (nothing in this
  repo runs the build). The
  deterministic state hashes of mc2_01, mc2_03 and mc2_19 are unchanged.
  The path tables (`pathCostTable`, `pathExistsTables`) stay `malloc`.
- **Overlay mips need no decision:** `initOverlay` keeps one mip per
  overlay texture in one slot, but `MC_MAX_MIP_LEVELS` is 1, so that
  slot is the per-level index too, and indexing by level would change
  nothing.
- **Kept raw, as in the remaster:** the special-area footprints (a copy
  `MOVE_buildData` keeps for the object manager) and the ASE scratch copy
  in `msl.cpp` (made and freed around each helper object's parse). The
  texture cache's LZ blocks (`masterTextureNodes[].textureData`) are not a
  container job: the remaster has no LZ cache, its texture manager
  replaced it, so they go if that renderer work is taken, not before.
- **Still left:** the `system.cfg` reads above (kept for now).

### Decided for us

- **The leak on heap destroy stays** until slice 5 removes the heap. Freeing
  the blocks there now would turn any pointer kept past the heap's life
  into a use-after-free, a behaviour change in gameplay code without tests.
- **On-disk structs are untouched** (`code/ondisksizes.cpp`). No slice changes
  a saved struct.

## Watch

- **The Quest/Android build.** Bionic `malloc` behaves differently under
  memory pressure. The headset has no swap: watch `[MEM] peak resident` in
  `-autoexit` runs before and after slices 4 and 5.
- **ASan + UBSan smoke** (`smoke.yml`, `detect_leaks=0`). A slice that frees
  memory the old code never freed shows up here first.
- **MSVC.** `_msize`, `_aligned_malloc` or debug-CRT hooks must not appear in
  the shared code.
- **The ratchet** (`tools/cxx17_ratchet`). Its `ALLOC_ALLOWLIST` exempts
  `heap.*`. LG03 (raw `new` / `delete`) falls as slices 4 and 5 land: tighten
  the baseline with each one. It does not count `malloc` / `free`.
