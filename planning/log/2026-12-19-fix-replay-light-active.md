- 2026-12-19: Trees flickered on the Quest after the 30 Hz tick (#318,
  #337): a tree switches the sun off while it is transformed
  (`TreeAppearance::update`), and a frame with no tick replays the transform
  with lights 0 and 1's colour and intensity but not whether they were on,
  so trees were lit by the sun on about 7 frames in 12 and not on the rest.
  The replay now records and restores each light's on/off state
  (`mclib/msl.cpp`). Found with a new burst capture on the headset:
  `MC2_XR_SHOT=n MC2_XR_SHOT_COUNT=k` saves both eyes at half size on k eye
  frames in a row, kept on the GPU until the last so the frames keep their
  timing. Before: about 1,350 tree pixels changed brightness from frame to
  frame (mean 94 against 54) with the user's options, with the new graphics
  options all off, and with shadows off. After: 6 pixels in 24 frames.
- 2026-12-19: Enemy Vultures vanished on every frame with no tick, in cuts
  and in battle, when the player's lance had a Vulture of its own (the enemy
  Mad Cat and the player's Vulture were steady). A shape's textures belong
  to its type, shared by every instance; a mech puts its own paint in them
  before it transforms, and a GPU mesh counts its draw under that texture.
  The replay transformed every Vulture with the paint the last one drawn
  had left there, so only that one had room to draw
  (`MC_TextureManager::addRenderShape` drops the rest). The replay now
  records each transform's texture slots and puts them back before it runs
  it (`mclib/msl.cpp`). Caught by the user with `MC2_XR_SHOT_CUT=720,30`, a
  burst that many eye frames into each cut: the Vulture was in the tick
  frames only (`M.M..M.M.M..`), shadow and all; scripted `-mission` runs,
  whose lance has no Vulture, never showed it.
