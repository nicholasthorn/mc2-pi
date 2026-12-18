# Crash bundle (item 19 of REMASTER-ALIGNMENT.md, part 1)

Status: built (2026-12-18, PR #312). The user chose the crash bundle alone from
item 19: Bink movies through FFmpeg are declined (ours already play on every
target, through `pl_mpeg` and the data build's conversion), and the mission
and UI editors are deferred (about 47,000 lines on the remaster's Vulkan
renderer).

## Problem

A player's run writes `mc2.log` in the config folder (the files folder on
Android), and a crash adds `CRASH:` lines with a backtrace to it. The next
start renames it to `mc2.previous.log`, and the start after that overwrites
it: two launches after a crash, the crash's log is gone. A run that ends with
no trace at all (the system killed it, the player closed a game that had
hung, the headset lost power) looks the same as one that closed normally:
nothing says it went wrong. On Windows there is no dump to load in a
debugger.

## What the remaster does

`Platform/win32/Crash.cpp` (about 1,150 lines; the Linux and macOS files are
stubs): a ring of the last 64 KB of log lines, a folder per crash with
`crash.txt`, the ring and a minidump, a dump when the main thread stalls, a
session sentinel file (one still open at the next start, its process gone,
becomes a crash record), and a dialog.

## What we build

1. **The log's end says how the run ended.** A run that ends through
   `end_main` writes `[LOG] closed, exit code <n>` (through the crash
   handler's descriptor, so the log's size limit cannot drop it). Our log is
   already the remaster's ring and sentinel in one, on disk: what it ends
   with tells a clean end (`[LOG] closed, exit code 0`), a crash (`CRASH:`),
   a stop (`STOP: exiting`, or a non-zero code), a close by the system while
   in the background (`[APP] going into the background` last, which Android
   does to any backgrounded app), and a run that ended without a trace
   (none of these). The header promises the closing line, so a log from an
   older build, which has none, counts only its crashes and stops.
2. **The next start keeps a bad end's log.** Before the old log is renamed,
   it is read: if the run crashed, stopped or ended without a trace, its
   first 16 KB and last 512 KB are copied to
   `crashes/<start time>-<crash|stop|killed>.log` in the log's folder, and
   the new log says so in a `[CRASH]` line. The newest 10 runs are kept. The
   start time comes from the header line (`[LOG] MechCommander 2 <version>,
   started <time>`).
3. **Windows writes a minidump.** The exception filter writes
   `crashes/<start time>-crash.dmp` (threads, stacks and the memory they
   point at: a few MB) beside where the next start puts the log. `dbghelp`
   is loaded when crashes are first caught, not in the filter.

Only a player's run does this: an automated run (`-autoexit`, `-bench`)
keeps no log file, and its output goes to the script that started it.

## Not built, and why

- **A dialog.** The game runs in a headset and headless; the `[CRASH]` line
  and the `crashes/` folder are where to look. An in-game notice could come
  later, through the overlay.
- **A dump when the main thread stalls.** Part 2 if it is wanted: a watchdog
  thread that, on Linux and Android, signals the main thread to log its
  backtrace, and on Windows writes a minidump of every thread.
- **Uploading.** The remaster's Crashpad host sends reports to a server;
  there is none for this project.

## Testing

Pure logic in `GameOS/gameos/utils/log_file.cpp` with unit tests: how a log
ended, the start time from its header, the kept file's name, which old files
to remove. The rest by hand: a run killed with `kill -9`, a run crashed with
`kill -SEGV`, a clean quit, and on Windows a deliberate crash, each followed
by a start that keeps (or does not keep) the log.
