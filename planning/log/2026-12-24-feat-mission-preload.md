# 2026-12-24: where a mission's load time goes, and cheaper file lookups (`feat/mission-preload`)

The user asked whether a mission could load in the background during the briefing. Partly:
the study, the timings and the options are in `future-features/MISSION-PRELOAD.md`.

- `MC2_LOAD_TIMES=1` logs a load by stage and by kind of work (`utils/load_timer.h`).
- Archives look an entry up by its hash instead of going through all of them, and each object
  texture is looked for once per mission, not once per tree. On a PC, finding
  files took 0.8 to 1.6 s of the large `mc2_14`'s load and 0.2 to 0.3 s of the small `mc2_01`'s;
  now 0.04 s at most.
  `MC2_FAST_LOOKUP=0` is the old way.
- Omnitech's largest cost is another: compressing 211 MB of textures in memory,
  3 to 4 s of a load of 4.5 to 6 s.

PR #398. PC with llvmpipe only. The Quest runs that decide the next step are in `HARDWARE-TESTS.md`.
