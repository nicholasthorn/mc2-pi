# Loading a mission faster, and in the background

Status: step 1 (branch `feat/mission-preload`) and steps 2 to 4 (branch
`perf/texture-compress-threads`) built, 2026-12-24. Nothing is preloaded: on a Quest 3 the
load itself came down from 8 to 9 s to about 3 s, and what is left is mostly not reading.

## Problem

From Launch to the first frame the player waits. The user asked (2026-12-24) whether the
expensive parts of a mission could load in the background, during the briefing, the
logistics screens or a cutscene. The main target is the Quest 2.

## Answer

**Partly.** The next mission is known from the briefing on, and its files could be read and
unpacked by then on another thread. But that is a small part of a stock load. Most of the
wait is work that preloading cannot take over as the engine stands, and some of that work
was waste. Removing the waste (step 1) saves more than a stock preload could, with no
threads. For Omnitech the largest cost is compressing textures in memory, which other
threads could do.

## How a load goes

Everything is on the main thread, one stage after another: `Logistics::beginMission`, then
`Mission::destroy`, `Mission::init`, `Mission::start`, and the first frame, which bakes the
ground shadows (`code/groundbake.cpp`) before it draws.

- **Known early:** the mission's name, from mission selection on
  (`LogisticsData::getCurrentMission`). In multiplayer the host can still change the map.
- **Known at Launch only:** the player's mechs and pilots. `Mission::init` leaves them out
  and they are added after it.
- **`Mission::destroy` runs first.** It flushes the texture manager and drops the object
  types, the ABL library, the sounds, the terrain and the shape pools. So nothing the
  engine itself loaded during the briefing would survive to be used.

## Timings

`MC2_LOAD_TIMES=1` logs a load as `[LOADTIME]` lines, by stage and by kind of work
(`GameOS/gameos/utils/load_timer.h`). Time is counted once: a read inside a script compile
is a read. "Other" is everything not listed: shapes, placing objects, shadows, sound.

**These are from a PC (WSL, Mesa llvmpipe, minimum settings). They do not predict the
Quest or the Pi:** storage, processor and driver all differ. "Cold" is with the system's
file cache dropped. Medians of 3, in ms, before step 1 (`MC2_FAST_LOOKUP=0`):

| | total | find files | read | inflate | deflate | upload | other |
|---|---|---|---|---|---|---|---|
| GL `mc2_01` cold | 1964 | 300 | 60 | 276 | 121 | 358 | 844 |
| GL `mc2_01` warm | 1898 | 321 | 9 | 295 | 138 | 346 | 780 |
| GL `mc2_14` cold | 5048 | 1605 | 197 | 503 | 279 | 500 | 1890 |
| GL `mc2_14` warm | 3876 | 1252 | 18 | 452 | 254 | 413 | 1426 |
| GLES `mc2_01` cold | 1780 | 286 | 55 | 253 | 115 | 251 | 709 |
| GLES `mc2_01` warm | 2099 | 314 | 10 | 326 | 155 | 390 | 858 |
| GLES `mc2_14` cold | 4898 | 1506 | 235 | 538 | 281 | 500 | 1838 |
| GLES `mc2_14` warm | 3722 | 1336 | 21 | 478 | 268 | 352 | 1298 |

Image decoding is 2 to 5 ms and the script compiler about 10. Other sessions were using the
machine: the same runs in a quieter hour took 1.5 to 1.8 s (`mc2_01`) and 2.9 to 3.5 s
(`mc2_14`). Compare rows with each other, and treat the totals as rough.

Omnitech `a_0_1`, GL, warm, 5 runs: 4.5 to 6.0 s in all, of which **deflate 3.0 to 4.0 s**.
In the last run, of 6004: deflate 3960, upload 308, inflate 290, find 217, read 206, other 930.

**On the Quest 2** there is one older figure, from before these timers (`PROGRESS.md`,
2026-11-13): Omnitech's `innersphere1` took about 11.8 s, against 3.0 s on the PC. Nothing
says how those seconds divide, and no stock mission has been timed there.

What the large parts are:

- **Finding files.** `mc2_14` made 94,000 path calls for 5,200 different names; 92,000 found
  nothing. `objectTextureName` looked for each object's texture again for every tree and
  building. `a_treeclump1xx.tga`, which stock data does not have, was looked for 2,823 times,
  at 12 paths each, and each miss went through all 8,176 archive entries. Step 1 ends this.
- **Deflate.** The texture manager keeps textures compressed in memory. Stock object textures
  come compressed from the archives; terrain tiles and a mod's loose files are compressed
  during the load. Omnitech's `a_0_1` compresses 211 MB.
- **The first frame's "other"** is mostly the ground bake: `[GROUNDBAKE]` has its time. It
  needs the finished map.

## Can it run early?

| Work | Early? | Why |
|---|---|---|
| Find files | gone | Step 1 |
| Read | worker | With its own file handles. The engine's are shared: one `FILE*` with a position per archive |
| Inflate | worker | With its own buffers. `LZPacketBuffer` is one global for archives and packets |
| Deflate | worker | zlib keeps no global state, but `lzBuffer1` and `lzBuffer2` are shared |
| Image decode | worker | Not worth it for stock |
| Upload | main thread, in slices | The GL context is there. Costs frame time in VR, and `flush` would drop the textures |
| Scripts (ABL) | no | The compiler is all globals, and it is 10 ms |
| Terrain, objects, shapes | no | They fill globals that `Mission::destroy` resets, and terrain can use the random numbers |
| Ground bake | no | Needs the finished map. Could be split over threads, or kept on disk |

## Options

**A. Warm the system's file cache.** A thread reads the mission's files during the briefing
and throws the bytes away. A miss costs nothing. It helps only the first load after a start:
cold runs were from no slower at all to 1.2 s slower here. Omnitech's `a_0_1` makes 448 MB of reads.

**B. Read and unpack into a cache of our own.** A worker with its own handles fills a map
from file name to bytes, which `File::open` asks first. The most it can save on a stock
mission is read plus inflate: 0.3 to 0.7 s here, of 1.4 to 3.2 s after step 1. It needs a
list of the files a mission opens, a limit on memory, and care with the file layer.

**C. Compress on several threads during the load.** No preloading: the main thread hands each
tile to a few workers and carries on. Nothing for the player to change or cancel, and so
nothing to throw away. It aims at the 3 to 4 s that Omnitech spends on it, and at 0.1 to 0.3 s of a stock
load. How much of that it wins depends on the processor, and is not measured.

**D. Run the mission's setup early.** Would save the most, but the logistics screens and the
mission share the texture manager, the sound system, the shape pools and dozens of globals.
It means two of each, or logistics running inside a loaded mission. That is a large refactor
for the user to decide on. Not recommended.

**E. Less work.** Split the ground bake over threads, or keep its result on disk as the
terrain textures are (`mclib/terrain_cache.cpp`).

### What a preload (A or B) has to handle

- **Another mission chosen, or backing out:** drop the cache. It is keyed by file, so
  anything left is still right, and only takes memory.
- **Skipping the briefing or cutscene:** Launch takes what is ready and loads the rest as now.
  It never waits for the worker.
- **Loading a save, or a restart:** nothing was preloaded; the normal load. A restart finds
  the files in the system's cache already.
- **Multiplayer:** the map can change up to the start. Begin only when it is final, or not
  at all.
- **Mods, Omnitech included:** the worker must find files as `File::open` does (the mod's,
  then the game folder's, then the archives'), or it caches the wrong one. The key is the
  path that was found, not the name asked for.
- **Memory:** a fixed limit, such as 64 MB, dropped when the load ends. Omnitech's raw
  terrain (195 MB) would not fit it.
- **Stutter:** one worker at low priority. On the Quest the briefing is drawn at the headset's
  rate, and dropped frames there are worse than a longer load.
- **Any miss, error or unfinished file** falls back to the normal load.
- **Random numbers:** a worker that only reads and unpacks never draws one.

## Steps

1. **Cheaper lookups (built).** Each archive keeps its entries sorted by hash
   (`FastFile::openFast`), and where each object texture was found is kept until the textures
   are flushed (`mclib/object_texture_size.h`). `MC2_FAST_LOOKUP=0` is the old way. Same runs,
   alternating with the ones above:

   | | before | after | find files, before and after |
   |---|---|---|---|
   | GL `mc2_01` cold / warm | 1964 / 1898 | 1509 / 1375 | 300 / 321, now 33 / 9 |
   | GL `mc2_14` cold / warm | 5048 / 3876 | 3024 / 2933 | 1605 / 1252, now 41 / 19 |
   | GLES `mc2_01` cold / warm | 1780 / 2099 | 1647 / 1441 | 286 / 314, now 18 / 10 |
   | GLES `mc2_14` cold / warm | 4898 / 3722 | 3188 / 2906 | 1506 / 1336, now 38 / 22 |

   The find column is the reliable one. In the quieter hour it was 217 to 307 on `mc2_01` and
   838 to 1038 on `mc2_14`, and the whole load of `mc2_14` came down by 0.6 to 1.2 s. Omnitech's
   `a_0_1` went from about 170 to 25, little against its 4.5 to 6 s. `[STATEHASH]` is the same with it on
   and off, and `mc2_14` opens the same 1,104 files.
2. **Timed on a Quest 3** (the user's; no Quest 2 was at hand), in a test copy of the app
   with the user's options. Total ms:

   | | after step 1 | after steps 3 and 4 |
   |---|---|---|
   | `mc2_14` | 2913 | 1979 |
   | Omnitech `m1_0101` | 8300 to 8800 | 2426, 2405 |
   | Omnitech `mw2_7_1` | 7648 to 8021 (3 loads, threads off) | 3303, 2922 |

   Before step 1 `m1_0101` took 10.2 s and `mc2_01` 2.4 s (1.4 to 1.5 s after it). One load
   each where one figure is given. The missions were picked by file size; not all of
   Omnitech's were timed.
3. **C, compress on several threads (built).** `mclib/texture_packer.h`: `loadTexture` and
   `textureFromMemory` hand over the raw bytes, up to four threads compress them, and the load
   waits for the last before the first frame. At most 32 MB wait at a time; past that the
   loading thread helps. It took `mw2_7_1` from 7.8 to 3.9 s by itself.
4. **E and less reading (built).**
   - The ground bake shares its casters and rows out over the same number of threads
     (`mclib/load_threads.h`): `m1_0101` 1430 to 440 ms, `mw2_7_1` 485 to 190, `mc2_14` 1059 to 344.
   - `File::readLine` read a whole buffer from the disk for every line, then moved back. Lines
     now come from an image of the file, read once: `mw2_7_1` 609,000 reads to 103,000.
   - A mission that paints no transitions never gets a tile list, so each load read every
     source tile and mask for nothing: 380 MB in `m1_0101`. They are read when a transition
     first needs them.

   `MC2_LOAD_THREADS=0` does the compression and the bake on the loading thread.
5. **A or B**: not worth building on these figures. Reading and inflating are 0.25 to 0.4 s of
   an Omnitech load on the Quest 3, and 0.65 s of `mc2_14`'s 2.0 s.

## Affected areas

Step 1: engine (`mclib/ffile.*`, `mclib/txmmgr.cpp`), timers in GameOS, `mclib/` and `code/`.
Steps 3 and 4: `mclib/txmmgr.*`, `mclib/file.*`, `mclib/terrtxm.*`, `mclib/ground_bake.*`,
`code/groundbake.cpp`.
No GL call or shader changes, so both renderers are treated alike.

## Verification

- `[STATEHASH]` the same with a step on and off (`scripts/smoke.sh --deterministic`).
- The same files opened, for anything that touches lookups.
- `[LOADTIME]` before and after, alternating, on the machine the claim is about.

## Open questions

- The Quest 2 has not been timed. Its processor is slower, so the threads should matter at
  least as much, but whether four of them disturb its compositor during a load is not known.
- What is left on the Quest 3 in `mw2_7_1`: one large image decoded (0.5 s), and "other" (1 s).
- The timers miss the start of a load from a save and of a multiplayer game: those begin at
  "setup", without the teardown before it.
