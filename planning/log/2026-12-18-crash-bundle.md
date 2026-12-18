# Crash bundle (2026-12-18)

Item 19 of `REMASTER-ALIGNMENT.md`, part 1. The user chose the crash reporter
alone from item 19: FFmpeg Bink movies are declined (ours play on every
target through the data build's MPEG-1 and `pl_mpeg`), and the mission and
UI editors are deferred. Spec: `planning/future-features/CRASH-BUNDLE.md`.

The problem: a crash's log was overwritten two starts later, a run that ended
with no trace (killed, hung and closed, out of power) looked like a clean
one, and Windows left no dump.

- A run that ends through `end_main` writes `[LOG] closed, exit code <n>`,
  through the crash handler's descriptor, so the log's size limit cannot drop
  it. The log is then the remaster's ring and session sentinel in one, on
  disk: its end tells a clean end, a crash (`CRASH:`), a stop
  (`STOP: exiting`, or a non-zero code), a close by the system in the
  background (Android) and a run that ended without a trace.
- The next start, before renaming the log, keeps a crash's, a stop's or a
  traceless end's in `crashes/<start time>-<crash|stop|killed>.log` (its
  first 16 KB and last 512 KB), says so in a `[CRASH]` line, and keeps the
  newest 10 runs. Pure logic in `GameOS/gameos/utils/log_file.cpp`, with
  unit tests.
- Windows writes `crashes/<start time>-crash.dmp` from the exception filter,
  through `GameOS/src/platform_crashdump.cpp` (the platform layer, where the
  legacy-idiom ratchet lets native Windows calls be); dbghelp is loaded when
  crashes are first caught, and the folder made then.
- Docs: `dist/INSTALL.md` and `android/README.md` say where the kept logs
  are; `HARDWARE-TESTS.md` has the Windows and Quest checks.

Not built: a dialog (the game runs in a headset and headless), a dump when
the main thread stalls (part 2 if wanted), uploading (no server).

Verified, Linux x64 desktop GL under Xvfb, a scratch HOME: a clean end
(`-suspendexit`) keeps nothing; a run killed with `kill -9` is kept as
`-killed.log` with the `[CRASH]` line in the next log; a run sent `SIGSEGV`
is kept as `-crash.log` ending in its backtrace; clean starts after them keep
nothing more. `check.sh` on desktop GL and GLES. Not run: the Windows
minidump (CI builds it), Android (the APK is not built by CI), the Quest.
