# 2026-12-22: one view for the whole frame (`refactor/one-view`)

Phase 2, item 3 (`ARCHITECTURE-REFACTORING.md`). Terrain, objects and the texture
manager each asked the session how to draw. A frame's geometry is made well
before it is drawn, and a mission script (a cut) runs in between, so two of
them could get different answers in one frame.

- `Camera::view` is taken at the start of the camera's update and kept until the
  next one; `drawnView()` gives it to what builds or draws the frame. The
  interface's own cameras (mech lab, briefing) draw with theirs.
- The sky is one of the view's values too (`View::sky`), so that it goes with the ground's
  edge.
- Not about the picture, so still asked of the session: the sticks, slow
  typing, `isVR` for scripts.
- Still taken live: the eyes' poses, and the camera's place over the table, which
  has to match them.

What a headset draws is still more than a player can select (`selectable` in
`objmgr.cpp`). Only a frame in which the view changes can come out differently.

Checked on a PC against the code before it, mc2_19, 480 frames, flat, `-stereo`,
`MC2_VR_PATHS=1` and that with a turned head, on desktop GL and GLES (llvmpipe): the
same game state every frame; screenshots identical on GLES, and on desktop GL as far
apart as two runs of one build. The tabletop forced on a desktop, and switched on
and off in mid-mission, plays the same too. Switched where a mission script would,
between the ground being built and drawn (a temporary hook, not kept): the code
before it drew two frames with a ground built for the other view, this draws none.
Not run on a headset, a phone or the Pi.
