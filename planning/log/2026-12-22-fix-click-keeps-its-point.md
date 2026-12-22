# 2026-12-22: a VR click goes where it was made (`fix/click-keeps-its-point`)

Phase 3's reproduction item (`ARCHITECTURE-REFACTORING.md`). A click was three
things kept apart: the button (latched until the game next samples input), the
cursor's position and the world point under the ray (both always the newest).

- A headset frame that finds the path worker busy skips the interface. A click made
  in it went to wherever the ray had got to, or, press and release being sampled in
  different places, was a drag and no order. Shown by a test first.
- With nothing skipped, the cursor is held still while the trigger is pulled, but
  the order still went to the live ray's point. Found by reading.
- `PointerLatch` keeps each press and release with its position and world point and
  gives them to the interface one sample at a time. A click hold keeps its world
  point too, so a box dragged out starts where the trigger was pulled.
- A trigger let go within one headset frame still lets go at the held point. While
  the player moves the camera with the trigger held, the point is the ground under
  the beam, as before: that is how a box is drawn wider than the view.
- On a phone's tabletop, three skipped frames in a row made the touch code think the
  mission was over, and a finger lifted then missed the battle under it. It now
  counts only the frames the game runs.
- `vrWorldPickPoint` and its file-static state are gone: the game asks
  `gos_GetVRWorldPoint` for the point that belongs to the cursor it was given.
- A mission that ends takes the clicks it has not seen with it (`gos_VRMissionOver`).

The mouse on a flat screen does not go through any of this. Touch uses the same
latch.

Left for later (phase 3's sample hand-off): the unit under a click is still found
by its screen position when the game samples it, not kept with the click.
