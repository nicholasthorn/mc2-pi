# 2026-12-23: a loaded mech's weapon mounts keep their countdown (`fix/saved-weapon-mounts`)

After a load, a mech could fire a weapon that it could not have fired without
the load. A mount that has just fired is held back for a moment. The save has
room for ten mounts, but got the first ten *bytes*: two and a half countdowns.
From the third mount on they were ready at once. Found by playing the scripted
battle of `mc2_19` with and without a load and comparing them tick by tick.

- `mclib/savednodes.h` saves and loads the mounts by number, with unit tests.
  The save's format does not change: the room was there. Older saves load as
  they did, and older builds read the new ones.
- `MC2_STATE_LOG_RESEED=0` makes the state log only watch. It draws a random
  number and reseeds each tick otherwise, which changes the battle.

What the battle showed is in `planning/ARCHITECTURE-REFACTORING.md`, "What made
the battle of `mc2_19` drift". The other cause is that a save does not hold the
random numbers' state. The user decided to keep that (2026-12-23): a loaded
battle rolls new numbers, at the same odds. It is under "Kept as shipped".
