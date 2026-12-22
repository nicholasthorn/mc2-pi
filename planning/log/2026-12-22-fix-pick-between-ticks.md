# 2026-12-22: the mouse finds units on every frame (`fix/pick-between-ticks`)

- Since the 30 Hz tick, the interface runs on frames with no tick too (above 30 fps on
  a PC, in VR on most headset frames). The search for what is under the mouse took the
  units' last update to be on the turn before this one; on such a frame it was on this
  one, so it found no unit and no building. A click taken there was a click on the
  ground, and the target cursor flickered.
- The object manager now says which turn it last updated on, and the per-triangle test
  for buildings takes this turn's shapes as well.
- Measured on mc2_19 at a quarter of the speed, so that most frames have no tick: 46
  units counted as in view on a frame with one, none on the others; after, the same
  units and buildings are found under the mouse on both.
