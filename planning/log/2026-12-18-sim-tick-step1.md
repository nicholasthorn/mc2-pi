# 2026-12-18: the fixed 30 Hz tick, step 1 (item 15)

PR #313, after the spec (#308). `Mission::update` is split into a frame part
and a sim part along the remaster's `updatePass`, and runs 0 to N ticks of the
sim part out of the remaster's `TickClock` (`code/sim_tick_clock.h`, copied as
item 14's headers were; the loop's rules in `code/sim_tick_loop.h`, with
tests). On in VR, `-bench` and `-deterministic` only (the user's decision);
flat play keeps its single pass. The fixed step takes the tick's bits, so
`[STATEHASH]` changes once; the bench CSV has a `ticks` column. Desktop GL and
GLES (llvmpipe): the five smoke missions deterministic twice, with the same
hashes on both (also with the path worker on); the flat pass's hashes
unchanged with the tick forced off; the UI walks and the multiplayer battles.
Headset checks in `HARDWARE-TESTS.md`.
