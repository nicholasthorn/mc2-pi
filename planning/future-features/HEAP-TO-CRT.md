# The engine heap: to the C runtime allocator and standard containers

Step 11 of `REMASTER-ALIGNMENT.md`, fourth item. The Vulkan remaster removed the
2001 heap layer (`mclib/heap.*`, the per-class `operator new`, the named heaps)
and allocates with the C runtime. This is our path to the same place, one safe
slice at a time, behind the existing API, so each slice is a small PR that CI's
sanitized smoke and the Quest build can judge on its own.

## Where we are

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
     check (`r*c + length`) was still wrong, and left: a follow-up PR
     (branch `remove-bitflag`, stacked on this one) deletes both classes,
     the two globals and the dead code that named them.
   - No unit test: the tests never link `heap.cpp`. The sanitized smoke is
     the check. The class itself goes with the named heaps in slice 5.
4. **Per-class `operator new` / `delete`.** Remove them class by class. A
   class with a vtable built in heap memory keeps placement `new`
   (`testing-conventions.md`). This is the step where ASan sees the most
   change; one directory per PR.
5. **Call sites.** `systemHeap->Malloc/Free` becomes `malloc/free`, or a
   standard container where the block is an array that is grown or copied by
   hand. Then the named heaps go. One directory per PR, `mclib/` first, `code/`
   last.
6. **`system.cfg` heap sizes.** Keep reading them, so old configs load, and
   ignore them, as the remaster does.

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
