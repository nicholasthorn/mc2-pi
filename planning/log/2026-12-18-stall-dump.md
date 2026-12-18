# 2026-12-18: stall dump (`stall-dump`)

The user chose the stall dump after weapon supply: part 2 of the crash
bundle (`CRASH-BUNDLE.md`, #312). Spec: `planning/future-features/STALL-DUMP.md`.

- The main loop beats once a pass (`gos_StallWatchBeat`, `gameosmain.cpp`);
  a watchdog thread (`gos_logfile.cpp`) checks it once a second. After
  `MC2_STALL_SECONDS` (default 20, 0 off, at most an hour) without a beat it
  writes `STALL: the main thread has not finished a frame in N s`, and when
  the loop moves again `STALL: over after N s`.
- Linux and Android: the watchdog sends the main thread `SIGUSR2`, whose
  handler writes its stack as `STALL:   #i module+0xoffset` lines, the
  crash handler's format and unwinder (now shared by both). Windows: a
  minidump of every thread, `crashes/<start>-stall.dmp`, a player's run and
  its first stall only (`platform_crashdump_stall`).
- Not counted: time in the background (`gos_IsInBackground`, now an atomic
  flag, as the watchdog reads it from its thread) and a run under a
  debugger (`IsDebuggerPresent`, or `TracerPid` in `/proc/self/status`).
- The next start names an unrecovered stall in a run that never closed:
  `RunEnd::hung`, kept as `crashes/<start>-hung.log`, with "[CRASH] the last
  run hung (...)". A stall that ended is not kept.
- `MC2_STALL_TEST=<seconds>` makes the main loop sleep that long at its
  300th pass, for tests. Both are gates (`Gates/gate_rows.inc`).
- Pure logic with tests: `GameOS/gameos/utils/stall_watch.h`
  (`test_stall_watch.cpp`) and the `hung` end in `log_file`
  (`test_log_file.cpp`).

Verified: `scripts/check.sh` on GL and GLES (WSL, GCC): builds, unit tests,
ratchet, cppcheck. Headless under Xvfb + llvmpipe, both renderers:
`MC2_STALL_SECONDS=3 MC2_STALL_TEST=8` logs the stall, the main thread's
stack and its end, and the run closes with exit 0; the GLES run also caught
a real 9 s stall while loading (llvmpipe), logged and not kept. A player's
run killed during a 120 s stall was kept as `-hung.log` by the next start.
`[STATEHASH]` for mc2_01, 03, 17 and 19 at 3000 frames unchanged on GL and
GLES. Not built locally: Windows MSVC and Clang (CI). Not run: the Windows
dump and the Quest (`HARDWARE-TESTS.md`, "Stall dump").
