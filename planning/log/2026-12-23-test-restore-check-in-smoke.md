# 2026-12-23: smoke checks that a loaded battle plays on (`test/restore-check-in-smoke`)

`smoke.sh --play-on TICKS` saves a battle at turn 100, plays on, loads the save
and plays the same ticks again, in one run, then compares the gameplay state of
every tick (`MC2_STATE_LOG`, `scripts/restore_compare.py`). `smoke.yml` runs it
on `mc2_10` and `mc2_16`, 100 ticks each, on x64 desktop GL: after merges,
nightly, and on a PR that changes smoke's own files, which now include the
comparison and its list of known differences. About 15 s a mission.

- It fails on a missing tick (one in the middle too, and the first is named), a
  field that differs and is not in `scripts/restore_differences.txt`, and one
  that differs for longer than the list allows. The first differing tick and
  field come first in the message.
- The states before and after the load are kept in one compressed file beside
  the game's log, in the run's artifact.
- **It proves itself on each run**: with one unit moved in a copy of the real
  states, and with a tick taken out, the comparison must fail and name it.
- The known differences are narrower: a turret's flags must be the same but for
  "faces its target" (a field of its own now); gates 3 ticks (was 4), contacts
  2 (was 6).
- `--frames 0` leaves out the plain run of each mission.

The state log reseeds the random numbers each tick, so a pass does not say that
an ordinary battle goes on the same: that is the plan's next item (`mc2_19`).

Run here on x64 desktop GL (llvmpipe, WSL): both missions pass; the check fails
with an allowance one tick too small and with a line taken out of the list.
Not run: GLES and the sanitized build, on which the step does not run in CI.
