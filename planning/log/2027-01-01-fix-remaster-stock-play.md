# Three remaster fixes that change stock play (2027-01-01)

Branch `fix/remaster-stock-play`. Held back from PR 417 because they change how
the stock game plays; the user chose them on 2027-01-01.

- **A mech turns the short way** (5b2f3da4da). Pivoting to walk forward again, a
  turn to the left was given as one to the right, so a mech 30 degrees off went
  round the other 330. The limits of the other pivots were right.
- **A salvaged enemy still counts** towards "destroy a number of enemies"
  (999073b851): mc2_06, mc2_09, mc2_18 and mc2_19 have that goal. A salvaged unit
  is on the player's team, so the count went down by one. Ours marks such
  a unit with an object flag (`OBJECT_FLAG_SALVAGED`) in place of the remaster's
  `salvaged` member, as saves already keep the flags: a load would otherwise lose
  the count again. In an older save they do not count, as before.
- **A move order to an object that is not there fails** (723f42053e): a script got
  "done". No stock script reads the answer of this command.

The fourth, 7f7b7f5e37 (a destroyed vehicle's effect at the wreck), is already in
from PR 424.

**Left for the user:** the same count in "capture or destroy a number of enemies"
still misses a captured unit; the remaster fixes it in 1a3836e760, which also
changes other goals and the enemy's behaviour. Also 3b9ce14bbb, 17be2e8a11,
b32a1f8587, 73c5e77cd9 and the blast half of ed1f849e67.

**Checked:** Linux x64, desktop GL. Five battles with a fixed seed (mc2_01, 05, 10,
16, 19) end as before, which says that none of them reaches these paths: the unit
tests cover the turn, the count and the order, and the play is in
`planning/HARDWARE-TESTS.md`. Saving, loading and resuming pass (mc2_03, 10, 16).
