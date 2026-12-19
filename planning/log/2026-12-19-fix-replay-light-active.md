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
  The user also saw the enemy mechs and the compass flicker; neither is lit
  that way and neither was caught in a capture, so they are left for a check
  in the headset (`HARDWARE-TESTS.md`, "The rest between ticks").
