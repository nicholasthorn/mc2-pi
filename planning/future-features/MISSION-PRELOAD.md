# Loading a mission faster, and in the background

Status: step 1 built (2026-12-24, branch `feat/mission-preload`). The rest is not built and
waits for Quest timings and the user's choice.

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
| GL `mc2_01` cold | 1624 | 264 | 63 | 234 | 118 | 244 | 690 |
| GL `mc2_01` warm | 1467 | 217 | 7 | 222 | 116 | 248 | 646 |
| GL `mc2_14` cold | 3166 | 892 | 122 | 304 | 205 | 321 | 1365 |
| GL `mc2_14` warm | 2879 | 838 | 14 | 287 | 197 | 302 | 1273 |
| GLES `mc2_01` cold | 1823 | 307 | 62 | 246 | 130 | 298 | 727 |
| GLES `mc2_01` warm | 1711 | 274 | 8 | 242 | 118 | 282 | 747 |
| GLES `mc2_14` cold | 3523 | 1038 | 109 | 297 | 195 | 354 | 1478 |
| GLES `mc2_14` warm | 2951 | 852 | 15 | 297 | 206 | 312 | 1279 |

Image decoding is 3 ms and the script compiler about 10. An earlier set of runs, on a busier
machine, was 20 to 40% slower throughout: compare within a table, not across them.

Omnitech `a_0_1`, GL, warm, one run: 5842 in all, of which **deflate 3873**, upload 345,
read 199, find 170, inflate 109, other 1048.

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
cold minus warm is 0.1 to 0.6 s here. Omnitech's `a_0_1` makes 448 MB of reads.

**B. Read and unpack into a cache of our own.** A worker with its own handles fills a map
from file name to bytes, which `File::open` asks first. The most it can save on a stock
mission is read plus inflate: 0.23 to 0.43 s here, of 1.2 to 2.4 s after step 1. It needs a
list of the files a mission opens, a limit on memory, and care with the file layer.

**C. Compress on several threads during the load.** No preloading: the main thread hands each
tile to a few workers and carries on. Nothing for the player to change or cancel, and so
nothing to throw away. It aims at 3.9 of Omnitech's 5.8 s, and at 0.1 to 0.2 s of a stock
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
   | GL `mc2_01` cold / warm | 1624 / 1467 | 1490 / 1218 | 217 to 264, now 9 to 25 |
   | GL `mc2_14` cold / warm | 3166 / 2879 | 2274 / 2070 | 838 to 892, now 14 to 32 |
   | GLES `mc2_01` cold / warm | 1823 / 1711 | 1418 / 1216 | 274 to 307, now 9 to 16 |
   | GLES `mc2_14` cold / warm | 3523 / 2951 | 2291 / 2361 | 852 to 1038, now 18 to 27 |

   The find column is the reliable one: totals vary by 0.2 to 1 s between runs. Omnitech's
   `a_0_1` went from 170 to 25, little against its 5.8 s. `[STATEHASH]` is the same with it on
   and off, and `mc2_14` opens the same 1,104 files.
2. **Time it on the Quest** (`HARDWARE-TESTS.md`, "Mission load times"). Everything below
   depends on it.
3. **C**, if deflate is as large there with Omnitech as here.
4. **E**, if the ground bake is.
5. **A or B**, only if reading and inflating turn out to be a large part on the Quest.

## Affected areas

Step 1: engine (`mclib/ffile.*`, `mclib/txmmgr.cpp`), timers in GameOS, `mclib/` and `code/`.
No GL call or shader changes, so both renderers are treated alike.

## Verification

- `[STATEHASH]` the same with a step on and off (`scripts/smoke.sh --deterministic`).
- The same files opened, for anything that touches lookups.
- `[LOADTIME]` before and after, alternating, on the machine the claim is about.

## Open questions

- Does the Quest divide its time as the PC does? Path calls on its shared storage may cost
  more, which would make step 1 worth more there. Not measured.
- How many threads can a load use on the Quest 2 beside the VR compositor?
- The timers miss the end of a load from a save and of a multiplayer start: those begin at
  "setup", without the teardown before it.
