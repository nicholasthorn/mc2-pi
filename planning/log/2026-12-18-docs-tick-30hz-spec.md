# 2026-12-18: spec for the fixed 30 Hz tick (item 15)

Branch `docs/tick-30hz-spec`. `future-features/SIM-TICK.md` specs item 15 of
`REMASTER-ALIGNMENT.md`: the remaster's `TickClock` (whole 1/30 s ticks out of
banked real time times speed), in three steps: the clock and fixed game time,
game speed 0.25x to 4x (1x in multiplayer), then the frame and sim parts of
the update with units drawn between ticks. It records today's three clocks
(flat frame step with wall-clock mission time, `-bench`'s fixed step, VR's
30 Hz step with variable length), how the path worker and multiplayer fit,
and what changes for players (below 10 fps the game slows; ABL timers and
mission time agree). One question for the user: whether flat play waits for
step 3 before it ticks (recommended) or switches with step 1. Docs only.
