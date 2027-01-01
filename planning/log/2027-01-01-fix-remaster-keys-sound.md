# Keys, HUD and sound from the Vulkan remaster, batch 10 (2027-01-01)

Branch `fix/remaster-keys-sound`, on top of `fix/remaster-play-orders` (PR 421).
Their `main` read at 1d95a99dd3.

**Keys and mouse**

- A command's release runs only after its own press: letting go of a key pressed
  with Ctrl no longer ends another command (part of 5f1ff67891). It also runs
  when the key came up while the mission was not updating, as in a cut.
- Force fire follows its whole key, with Shift, Ctrl or Alt; the waypoint and
  jump cursors say no where the order would be refused; the run and jump cursors
  end at their last frame (6b5d40f373).
- Alpha strike without a target takes the one of an attack order on a live enemy,
  not the friend a mech guards (a5cf06576e).
- An aimed shot is refused with both arms gone (9da4a8bbf7), or the head gone.
- Escape answers the quit question, and does not also resume (86ae72e84a); a
  click on it does not reach the pause menu's buttons under it. The
  key list releases only a pause it made (5b8b43c7dd).
- Two commands that change keys keep their waypoint versions (aef1325306).
- A fast double right click, and the first middle click of a session, are single
  clicks too (3cde500a56, 2d70353f18). All of a frame's mouse movement counts,
  and the map does not scroll on while the window is in the background
  (97c47abfce).

**HUD**

- The unit panel's list scrolls to its end, at one speed at every frame rate
  (part of e25862728b). The rear torso and the roster strip colour damage at the
  same point as the front, and the tenth unit is sorted too (21b77bce7a).
- The newest chat line is drawn when an older one is long (ed8412191d,
  8d8c0df12e). The pause menu's Objectives button follows the objectives
  (0bb27822d8).
- The small map: the mouse is over it only inside it, a click is the cell's
  centre, a neutral vehicle stays neutral (13f0ecf6bc, 4f653382ba, 3e6164b6dd).
- One time warning after a late load, not two (8ac82465ac). A 60 ton mech is
  heavy on the sensors, as it is everywhere else (220077f327).
- A word that just fits stays on its line (648c70e198).
- A mod's HUD layout with fewer pictures does not crash (7854592108; theirs
  leaves the unit bar out, ours only its cover picture).
- C-bills in the multiplayer set-up show as they are, not rounded to 5000
  (df64fb3d75).

**Sound**

- Sounds come from the side they are on when the camera is turned (f9163288cb).
- The volume sliders act on what is playing (49e855df7c), music included; a tune
  that is fading keeps its fade. A pilot message that has started is the
  exception: the next one has the new volume.
- The airstrike warning is heard when every channel is busy (805e3e2dd9,
  40d4f4f195).
- A third tune asked for during a cross-fade starts after it (b3069b5922); a tune
  cut off while it fades in fades out from there (52c87e8743).

**Drawing**

- A destroyed vehicle's effect starts at the vehicle (9e901dcfa3); a destroyed
  prop's `a_` textures keep their transparency (9fd14888e9); light at dusk when
  the sun has passed overhead (30a587338b); a film does not start with the last
  one's fade (2691046152).

**Left**

- The energy weapons key of 5f1ff67891, and the ammunition of defensive weapons
  in the unit panel (e25862728b): new behaviour, not faults.
- Checks for a HUD layout without the LAYMINES, SALVAGE or map buttons
  (a7d206659f): ours reads these in over twenty places, so three checks save
  nothing.
