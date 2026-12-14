# In-game cutscenes: staged camera work played inside a mission

The user's idea (2026-12-14): the engine-staged cutscenes
(`ENGINE-STAGED-ART.md`) played in the game itself, not as movies: a
mission that opens with one (a "fly in", as some stock missions do), one
set off by something in the mission, and one for a win or a loss.

**Status (2026-12-14):** the first stage is built: a mission spec's
`[[cutscene]]` with `when = "start"` and a `fly_in` (below), two ABL
functions for it (`getCameraAltitude`, `isVR`), and a fly-in on Thorin's
first mission. Triggered and ending cuts, and staged shots near the
ground in a live mission, are specified here, not built.

## What the engine already has

The 2001 scripting has a cutscene mode, and eight stock missions use it
(mc2_01, 03, 08, 10, 17, 18, m0101, the multiplayer script):

- `SetMovieMode` / `EndMovieMode` (`code/ablmc2.cpp`): the interface goes,
  commands stop, the screen letterboxes (`mclib/camera.cpp`: the bars take
  `MaxLetterBoxTime`, 5 s, to close in and as long to open), and the GUI
  is not updated (`code/missiongui.cpp`).
- Escape during movie mode sets `forceMovieEnd`; the script reads it with
  `ForceMovieEnd` and must end the cut itself.
- Camera calls: `set/getCameraPosition` (look-at point), `set/getCamera
  Rotation` (tilt, yaw, and on set the distance), `set/getCameraZoom`
  (field of view), goal versions that glide over a time, and
  `FadeToColor`.
- Sound: `playWave("name", 0)` streams `data/sound/name.wav`
  (`SoundSystem::playDigitalStream`), so a cut can carry a voice line;
  `playVideo` plays a movie in the radio window.
- The game goes on during a cut: units move and fight. Stock cuts run
  while nothing is close.

Two gaps, closed by the first stage:

- `getCameraRotation` returns 0 for the distance (`Camera::getRotation`
  leaves `z` empty), so a script cannot put the player's view back
  exactly. Stock scripts restore a rotation with that 0, which `setRotation`
  clamps to `AltitudeMinimum`: their view comes back at the nearest zoom.
  That is kept as shipped; the new `getCameraAltitude` returns the
  distance for new scripts instead.
- A script cannot tell the headset from a screen: the new `isVR`.

## The first run (2026-12-14)

Thorin's th01 ("Blind the Eye") with its fly-in, desktop GL under Mesa
llvmpipe, the stock camera limits (`AltitudeMinimum` 560, no free camera):
the camera starts 1500 out over the uplink station, the bars close in
while it turns 120 degrees and glides south over the hills, and it lands
on the lance at the landing zone, which is then the player's view. Seen:

- The bars take their 5 s to open after the cut, so the player has the
  interface back about 5 s after the camera stops (stock behaviour). A
  shorter close for a cut that ends on the player's view would help.
- Unit health bars show during the cut, as in the stock cuts; the
  cinematic camera (below) hides them.
- Not checked: Escape mid-cut (an `-autoexit` run ignores the keyboard),
  the voice line, GLES, the Quest (where the cut is skipped).

## When a cut plays

1. **Mission start.** The script's first run, before the player has
   control. Built.
2. **On a trigger** (spec, not built): `when = "<objective id>"` plays the
   cut when that objective succeeds (the script already watches objective
   status for `defect`: `checkObjectiveStatus`). Other triggers that fit
   the existing ABL: an area reached, a unit destroyed, a time. The battle
   goes on during the cut; a triggered cut is for a quiet moment (an
   objective done, the enemy gone), or it is short.
3. **Win and loss** (spec, not built). The engine ends a mission 5 s after
   its primary objectives resolve (`Mission::update`, `code/mission.cpp`),
   **unless the script returns -1**: "As long as the ABL script returns -1,
   we won't do this. NEEDED for Tutorials". So an ending cut is: the
   script sees the result (`checkObjectiveStatus` on the primaries, or
   `getObjectiveSuccess` / `getObjectiveFailed`), returns -1 while the cut
   plays, then `PLAYING` again; the engine then resolves the mission as
   before, with its 5 s countdown. Two cases the script cannot hold: all
   the player's units down (the engine's own check runs regardless) and
   the mission's time limit. A loss by losing the lance therefore ends
   with no cut, or the engine gives the script a way to hold that too.
   To check when it is built: that the objectives' result screen
   (`ControlGui::resultsDone`) and the win and loss music wait as well.

## Shots

- **Fly-in (built).** No coordinates to author: the script reads the
  player's start view on its first run, starts the camera high over a
  point (an objective, or a map point), turned round by `orbit` degrees,
  and glides to the start view (eased), which it then hands back to the
  player exactly. Everything stays within the normal camera's limits
  (distance from `AltitudeMinimum` to the maximum for the tilt), so it
  needs nothing from the free camera.
- **Staged shots (spec).** The boards `direct.py path` films are a list of
  keyed camera poses per shot. In a mission the same keys become the cut
  (a list of shots, each a few keys, joined by the script as
  `write_path_abl` does). The catch: the staged shots are close to the
  ground and were filmed with `MC2_FREE_CAMERA`, which a mission does not
  have. It lowers the near plane to 20 m (`GameCamera::update`), the
  distance floor to 25 m (`code/mechcmd2.cpp`), turns off the
  line-of-sight lift (`useLOSAngle`), raises the look-at point
  (`cameraLookHeight`) and hides unit bars and labels in movie mode
  (`Appearance::toEye`). For a live mission those become a **cinematic
  camera** that a script turns on for the length of a cut (a
  `setCinematicCamera(true)` ABL call, read where `freeCamera` is read
  now) and that `EndMovieMode` turns off. `AltitudeMinimum` is read once
  at start-up; the cinematic camera needs its own floor beside it.
- **Not in game:** the silhouette (a second, "plate" run), Dutch-angle roll
  (the camera has no roll) and grading are done to filmed frames. A shot
  that needs them stays a movie (`build_media`), or does without.
- Units in a cut are wherever the mission has them. Hiding and posing
  (`setObjectHidden`, `setMechGesture`) work in a live mission; a pose
  on a mech that is not disabled needs the cinematic camera
  (`execSetMechGesture`).

## VR

In the headset the player's head sits at the game camera (`VR-HEAD-CAMERA.md`):
a cut that moves the camera moves the player, which is the classic cause of
motion sickness. Built: a cut does not play in VR (`isVR`: the script skips
straight to the end). Later, in order of effort:

1. Hard cuts only: each shot's first pose held, joined by a fade to black
   (`FadeToColor`), no moving camera. Cheap, comfortable.
2. The cut on a flat panel in front of the player (the game camera
   rendered to a texture, the head free), as films are shown in VR. Needs
   a render-to-texture path on both renderers.

## Skipping

Escape on a keyboard. To check on the Quest: which controller button sends
Escape during movie mode (the menu button opens the in-game menu), and the
same for a gamepad.

## The spec format (built part)

```toml
[[cutscene]]
when = "start"            # the only value so far
voice = "th01_intro"      # optional: data/sound/th01_intro.wav, played as the cut starts
fly_in = { seconds = 8.0, over = "dish", orbit = 120.0, altitude = 1500.0, tilt = 50.0 }
```

`over` is an objective id (its marker point) or `[x, y]`; `altitude` the
starting distance (the engine caps it at the maximum for the tilt);
`tilt` the starting tilt, the start view's own if left out.

## Next steps

1. Triggered cuts (`when = "<objective id>"`), the fly-in form and a
   held-shots form.
2. Ending cuts with the -1 hold, and a check of what the engine does with
   the results screen and music while it is held.
3. The cinematic camera (engine), then staged shots from a board in a
   mission (`direct.py` writing keys for `build_mission`).
4. VR: hard cuts with fades, then the panel.
