- 2026-12-21: The salvage dropship flashed on the Quest: its update
  (`MissionInterfaceManager::updateVTol`) ran on the tick before the record
  of the objects' update began, so frames with no tick never drew it. It now
  runs inside the record, and its screen place follows the camera between
  ticks like the objects'.
- 2026-12-21: So that the next object to flash between ticks need not be
  found by eye, three checks (`mclib/msl.cpp`, `mclib/txmmgr.cpp`):
  `MC2_REPLAY_CHECK=1` replays each tick at once and compares every
  shape's texture counts and GPU lighting with the tick's own, logging
  `[REPLAYCHECK]` for each shape type that differs (smoke runs turn it on
  and fail on it, so CI catches the trees and Vultures kind of bug; a shape
  lit by a point light that a later object moved in the same tick is
  compared by its texture counts only); a shape transformed in a tick's
  update outside the record is logged once as `[REPLAY]` (the dropship's
  kind, also failing smoke); and the texture manager
  says once per texture when it drops a mesh draw it had no room counted
  for (how the Vultures vanished without a word). The ground cover flash
  the user also saw is not explained by any of these: ground cover is not a
  replayed shape, and the sun colour it reads is the same on both kinds of
  frame. It needs a headset capture.
  Shown to work: with the tree bug put back by hand mc2_01 fails within 4
  ticks naming every tree type, and with the objects' update moved outside
  the record it fails naming each shape type. Clean: mc2_01 at 3000 frames
  and mc2_03, ui1-3 at 600.
