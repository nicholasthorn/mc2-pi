# A dump when the main thread stalls (the crash bundle, part 2)

Status: built (2026-12-18, branch `stall-dump`). The user chose it after weapon supply, as
part 2 of `CRASH-BUNDLE.md` (#312). The remaster has one on Windows
(`Platform/win32/Crash.cpp`, a hang watchdog writing a minidump).

## Problem

A game that hangs (a loop that never ends, a deadlock, a wait on a network
that never answers) leaves a log that ends mid-run. The crash bundle keeps it
as `<start>-killed.log`, but nothing in it says where the game was stuck, and
"killed" also covers a run the system closed or the power ended.

## What we build

1. **A heartbeat.** The main loop counts each pass (`gos_StallWatchBeat`).
2. **A watchdog thread** checks the count once a second. When it has not
   moved for `MC2_STALL_SECONDS` (default 20; 0 turns it off) it writes, once
   per stall:
   - `STALL: the main thread has not finished a frame in 20 s` to the log,
     through the crash handler's descriptor;
   - **Linux and Android:** it signals the main thread (`SIGUSR2`), whose
     handler writes its own stack, as a crash does (`CRASH: #0 ...` lines'
     format, prefixed `STALL:`), and carries on;
   - **Windows:** a minidump of every thread,
     `crashes/<start>-stall.dmp` (a player's run only; the first stall of a
     run only, so a slow load does not fill the folder).
   When the count moves again it writes `STALL: over after <n> s`.
3. **The next start names a hang.** A log whose last `STALL:` line is a stall
   with no `STALL: over` after it, and no closing line, ended **hung**: it is
   kept as `crashes/<start>-hung.log`, and the new log says "hung (the main
   thread stopped and the run never closed)". A stall that ended and a run
   that closed normally are not kept (a long load is not a fault).
4. **Not counted:** time in the background on Android (the main thread waits
   in SDL there on purpose), and a run under a debugger (Windows
   `IsDebuggerPresent`, Linux and Android a tracer in `/proc/self/status`),
   where a breakpoint stops the main thread. Asked when a stall begins, so a
   debugger attached later counts too.

Every run gets it, automated ones too: a smoke run that hangs then prints
where, before the script's timeout kills it. A `STALL:` line does not fail a
smoke run (a slow load under llvmpipe is no error).

## A known risk

The stack is written from a signal handler on the main thread, with the
unwinder, as the crash handler does. If the main thread is stalled inside
the dynamic loader or while an exception unwinds, both of which hold locks
the unwinder takes, the handler can wait on them for good, and a stall that
would have ended does not. The crash handler accepts the same risk with a
dying process; here it is accepted because such a stall is rare and the
stack is the point of the feature. `MC2_STALL_SECONDS=0` turns it off.

## Pure logic, tested

- `GameOS/gameos/utils/stall_watch.h`: given the beat count, the time and
  whether the game is in the background, whether a stall begins or ends;
  the limit from `MC2_STALL_SECONDS`.
- `log_file`: the `hung` end, its name, its text, and the stall dump's name.

## Affected areas

Platform layer only (`GameOS`). Renderer, game, data and saves untouched;
`[STATEHASH]` unchanged (nothing it writes reaches the game).

## Tests

- Unit: `test_stall_watch.cpp`, `test_log_file.cpp`.
- Headless: a run with a small `MC2_STALL_SECONDS` and a forced stall
  (`MC2_STALL_TEST=<seconds>`: the main loop sleeps that long at its 300th pass) logs the stall, the
  main thread's stack and its end; a run killed during the stall is kept as
  `hung` by the next start. Both renderers.
- By hand (`HARDWARE-TESTS.md`): Windows (the dump opens in a debugger with
  the main thread's stack) and the Quest (the stack in `mc2.log`).
