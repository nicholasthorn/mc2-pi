# 2026-12-22: a VR click keeps its unit (`feat/click-keeps-unit`)

Phase 3 of `ARCHITECTURE-REFACTORING.md`, the last item but one.

- A click kept its place and its point on the ground, but the unit under it was looked
  for again when the game took the click. A trigger pull lasts several steps, so a
  moving unit could have walked on (the click missed it), or another walked in.
- The unit is now found as the frame is drawn, with the interface's own rule
  (`findUnitByMouse`: live before dead, others before the player's own), and goes with
  the point. While nothing is held it is the one the interface would have found: units
  and their boxes do not change between the drawing and the interface's next step.
- `test_vr_pointer.cpp` plays the same hand with 1, 2, 3 and 6 drawn frames to a step
  and expects the same orders, each with its own unit: the phase's exit check.
- On top of `fix/pick-between-ticks`, which this turned up.
- A unit that has gone by the time the game takes the click is not replaced by another
  that stands there: the click is then on the building or the ground.
- Only for a VR controller and a phone's tabletop. The mouse is as it was.
