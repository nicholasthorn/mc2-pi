# 2026-12-19: the fixed 30 Hz tick, step 4: the rest drawn between ticks (item 15)

After step 3 landed (#318), what it left at the tick (`SIM-TICK.md`, "Step 4"):

- **Animation frames, torsos and turrets.** Each node's place in its shape
  blends between the last two ticks, as the whole shape already did
  (`mc2::sim::blendNode`, `draw_blend.h`). The last tick's node poses are
  taken in `TG_MultiShape::TransformMultiShape` just before a tick computes
  them anew; the game's node matrices are not touched.
- **Shots in flight** are drawn between their head's last two places
  (`blendShift`), with their effect. Beams stay at the tick.
- **The camera following a unit** follows where it will be drawn, not its
  tick's place (`followShift`, `Appearance::drawnShift`, mechs and
  vehicles): the camera moves before the frame's ticks, so it looks ahead by
  them.

Left at the tick, with the reasons in the spec: effects that are not a
shot's, bars and select boxes on frames with a tick, a missile's trail
puffs.

Checked on Linux desktop GL under llvmpipe: the unit tests (four new
cases), `-deterministic` on the five missions gives step 1's hashes twice,
plain runs, the UI walks, the multiplayer battle and the path worker run
pass. How it looks needs a display and the headset (`HARDWARE-TESTS.md`,
"The rest between ticks").
