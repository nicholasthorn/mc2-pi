# In-game cutscenes: staged camera work played inside a mission

The user's idea (2026-12-14): the engine-staged cutscenes
(`ENGINE-STAGED-ART.md`) played in the game itself, not as movies: a
mission that opens with one (a "fly in", as some stock missions do), one
set off by something in the mission, and one for a win or a loss.

**Status (2026-12-14):** built: a mission spec's `[[cutscene]]` played
at the start, when an objective succeeds, or as the mission is won or
lost, with two shots (`fly_in`, `look`); three ABL functions for them
(`getCameraAltitude`, `isVR`, `getObjectivesStatus`); and the three kinds on
Thorin's first mission. Since then (same day): the cinematic camera, a
script's switch for what `MC2_FREE_CAMERA` does, and a `staged` shot of
keys on it. Then: in the headset, held views joined by fades ("VR").
Then (2026-12-15): a cut of several shots joined by hard cuts, and
`direct.py spec` writing a storyboard's picks as one; th01's win cut is
three shots from a board. Then (same day, branch `claude/director-cuts`):
cuts set off by meeting the enemy, shots that follow a unit, a voice line
per shot, a ship that lifts off, and an ending that stays black
("Directed cuts").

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

Three gaps, closed here:

- `getCameraRotation` returns 0 for the distance (`Camera::getRotation`
  leaves `z` empty), so a script cannot put the player's view back
  exactly. Stock scripts restore a rotation with that 0, which `setRotation`
  clamps to `AltitudeMinimum`: their view comes back at the nearest zoom.
  That is kept as shipped; the new `getCameraAltitude` returns the
  distance for new scripts instead.
- A script cannot tell the headset from a screen: the new `isVR`.
- A script cannot ask how the engine judges the mission in time: the
  stock `getMissionStatus` answers only once the 5 s countdown to the end
  has started (`Mission::getStatus`), too late to hold it. The new
  `getObjectivesStatus` returns `CObjectives::Status` (0 undetermined, 1
  won, 2 lost), the call `Mission::update` ends a mission on. The
  objectives are evaluated live each time they are asked, and the script
  runs after the units update in the frame, so it sees a result on the
  same frame the engine would.
- `SetMovieMode` did nothing while the last cut's bars were still opening,
  so a cut right after another lost its letterbox partway through, and an
  Escape that ended the first ended the second too. Now the bars close
  again from where they are and the skip is cleared (`Camera::setMovieMode`).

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
2. **On a trigger** (built): `when = "<objective id>"` plays the cut when
   that objective succeeds (`checkObjectiveStatus`). Other triggers that
   fit the existing ABL, not built: an area reached, a unit destroyed, a
   time. `when = "contact"` (built) plays as the lance first meets an
   enemy: one living enemy is tested a frame, in turn, for being within
   `within` metres (default 250) of a player unit and then in its line of
   sight, so the line-of-sight test runs at most once a frame. The battle goes on during the cut; a triggered cut is for a quiet
   moment (an objective done, the enemy gone), or it is short.
3. **Win and loss** (built). The engine ends a mission 5 s after
   its primary objectives resolve (`Mission::update`, `code/mission.cpp`),
   **unless the script returns -1**: "As long as the ABL script returns -1,
   we won't do this. NEEDED for Tutorials". So an ending cut is: the
   script sees the result (`checkObjectiveStatus` on the primaries, or
   `getObjectiveSuccess` / `getObjectiveFailed`), returns -1 while the cut
   plays, then `PLAYING` again; the engine then resolves the mission as
   before, with its 5 s countdown. The script asks `getObjectivesStatus`,
   holds from the first frame it says won or lost, starts the cut when no
   other is playing, and cancels the triggered cuts still waiting (on a
   frame where the last objective both triggers a cut and wins, the
   ending plays). Two cases the script cannot hold: all
   the player's units down (the engine's own check runs regardless) and
   the mission's time limit. A loss by losing the lance therefore ends
   with no cut, or the engine gives the script a way to hold that too.
   The battle goes on under a win cut, so the lance can be lost during
   it: `Mission::update` does not count that as a loss while the script
   holds a mission its objectives have won (stock ends the mission before
   then). An objective that fails during the hold still turns the result
   into a loss when the cut ends.
4. **A save mid-cut.** No save can be taken in movie mode on the PC, but
   the Android suspend save can. On resume, the mission's load turns
   movie mode off while the script's cut goes on, with no bars and no
   Escape, to its end. Android builds can reach this; a script that calls `SetMovieMode` again would fix it.

## Shots

- **Fly-in (built).** No coordinates to author: the script reads the
  player's start view on its first run, starts the camera high over a
  point (an objective, or a map point), turned round by `orbit` degrees,
  and glides to the start view (eased), which it then hands back to the
  player exactly. Everything stays within the normal camera's limits
  (distance from `AltitudeMinimum` to the maximum for the tilt), so it
  needs nothing from the free camera.
- **Look (built).** The camera cuts to a point (an objective or a map
  point), at a distance and tilt, and circles it by `orbit` degrees
  (eased), then gives the player's view back: the dish falling, the lance
  at the landing zone.
- **Staged (built).** A list of keys, each a look-at point (an objective
  or `[x, y]`) with its height above the ground, tilt, yaw, distance and
  field of view, at a time; straight lines between them, the last held,
  as `direct.py path` films a shot (`write_path_abl`). It plays on the
  **cinematic camera**: what `MC2_FREE_CAMERA` does for filming, switched
  on by the script for the cut (`setCinematicCamera(true)`, after
  `SetMovieMode`) and off by `EndMovieMode` (and a mission's load). On, the
  near plane is 20 m (`GameCamera::update`), the distance floor 25 m (the
  player's `AltitudeMinimum` kept aside and given back,
  `Camera::setCinematic`), the line-of-sight lift keeps only the camera
  clear of the ground (below),
  `setCameraPosition`'s z is the look-at point's height above the ground
  (`cameraLookHeight`), unit bars and labels are hidden in movie mode
  (`Appearance::toEye`), and `setMechGesture` poses any mech. Every site
  asks `Camera::isCinematic()`, which `MC2_FREE_CAMERA` also answers.
- **A low camera and the ground.** The flat game drops a ground triangle
  with a corner outside the depth range, as its camera never sees ground
  that near; a low staged camera does, and the dropped triangles under it
  left the haze showing at the bottom of the frame (th01's win cut, first
  runs; the same with `MC2_FREE_CAMERA`). VR had met this and fixed it
  for its eyes (`vr_edge_fade::nearTriangleDrawn`); the cinematic camera
  takes the same path in the game camera's own pass: every vertex in the
  terrain window projected, `w` kept signed (`Terrain::eyeSignedW`), and
  the GPU clips the triangles that cross the near plane. The camera is
  also kept 8 m above the ground under it (the engine's tilt-up loop, at
  `Camera::CinematicGroundClearance` instead of the player's 200 m), so a
  shot over rolling ground does not end up inside a hill. A unit whose
  base point is off screen is still culled, so a close-up keeps the
  subject's feet in frame (`MC2_DRAW_ALL` turns the cull off for filming,
  but draws objects behind the camera mirrored, so a live cut does not
  use it).
- **A cut of several shots (built).** `shots = [...]` in place of the one
  shot: any mix of `fly_in`, `look` and `staged`, each with its own
  seconds, back to back with a hard cut between them, as `write_path_abl`
  joins a board's picks. The cut's begin and end are as for one shot (the
  view read, movie mode, an ending held, Escape ending the whole cut). On
  a hard cut the script sets up the next shot once (`cutShot`): the
  cinematic camera on for a staged shot and **off** for a look or fly-in
  (their look-at height is `cutView`'s, which the cinematic camera would
  read as a height above the ground, and their distance floor is the
  player's), and the view's field of view back unless the shot's keys set
  their own. A fly-in lands on the player's view, so it can only be the
  last shot. `direct.py spec BOARD ANGLES picks WHEN` (campaigns repo,
  `thorin/staged/`) writes a board's picks as such a cut: each pick's move
  (`move.path`) as staged keys every 0.5 s (the eased move as straight
  lines), a held shot as one key. What the game cannot do it leaves out
  and says: hidden objects, poses, rolls, silhouettes. A board of map
  points only needs no scene. First run (2026-12-15): th01's win as
  three shots from `thorin/staged/th01_win_board.toml` (the wrecked dish
  from high, orbiting; the landing zone from low, pushing in on the
  lance; low among the mechs, swinging round), `--autoplay`, llvmpipe:
  flat, the shots cut at 3.0 and 6.5 s and the view is back at 9.5 s;
  with `MC2_VR_PATHS=1`, black, the three poses with hard cuts, black,
  the view, 12.5 s in all. The board was solved with no shoot-and-check
  round (the lance is wherever the battle leaves it), and the mechs
  still landed in frame. The desktop VR mirror shows a black band above
  the horizon in the low poses; not looked into (the headset may not).
- **Not in game:** the silhouette (a second, "plate" run), Dutch-angle roll
  (the camera has no roll) and grading are done to filmed frames. A shot
  that needs them stays a movie (`build_media`), or does without.
- Units in a cut are wherever the mission has them. Hiding and posing
  (`setObjectHidden`, `setMechGesture`) work in a live mission; a pose
  on a mech that is not disabled needs the cinematic camera
  (`execSetMechGesture`). The spec has no poses yet.

## VR

In the headset the player's head sits at the game camera (`VR-HEAD-CAMERA.md`):
a cut that moves the camera moves the player, which is the classic cause of
motion sickness. Built: in the headset (`isVR`) a cut is held views, no
moving camera (`render_vr_cut` in `build_mission.py`):

1. a fade to black (`FadeToColor`, 1 s) from the player's view;
2. the shot's first pose (a fly-in high over its point, a look at the
   circle's start, a staged shot's first key, on the cinematic camera),
   the voice line, and the fade in;
3. the pose held for the shot's length, or to the skip once the fade is in;
4. black again, the player's view put back, the fade in, the end.

A cut of several shots holds each shot's first pose for its length and
joins them with a **hard cut** by default: the next pose at once, no
fade. Chosen because a jump between still poses has no visual motion, so
none of the vection that makes a moving camera sickening (it is how
teleport and snap turning work); and because a fade costs 2.2 s per join
(1 s at the least, whole seconds, out and in), which would pad a 3 s shot
to 5 s and lose the cut's rhythm. Not yet judged in the headset: a jump
of place with no warning can disorient. `vr_join = "fade"` on the cut
joins its shots by a fade to black and back instead (step 5), to compare
on the Quest.

Each step waits 1.1 s for its 1 s fade: `fadeToColor` ignores a fade asked
for while one runs. The fade is whole seconds, because `execFadeToColor`
reads its time into a `DWORD`: 0.5 s is 0, and the fade is ignored (the
stock scripts' `fadeToColor(0, 0.1)` does nothing for the same reason;
left as shipped). A cut is 3.3 s longer than its shot, a skipped one
about 4.4 s in all. The headset keeps its own field of view (a staged key's
`fov` is not set), and the head turns as ever: the pose is where the player
stands and the direction they face.

The fade is a screen-space quad drawn at the end of each eye's pass
(`GameCamera::render`), so it fills each eye. The letterbox bars are drawn
the same way and would sit on the player's face: in the headset they are
not drawn. The flat game's cut is unchanged.

Later: the cut on a flat panel in front of the player (the game camera
rendered to a texture, the head free), as films are shown in VR. Needs a
render-to-texture path on both renderers.

## Skipping

Escape on a keyboard. On the Quest, the left controller's menu button
(`gos_xr`: the "escape" action sends Escape), which in movie mode ends the
cut (`MissionInterface::update`) and opens no menu. A gamepad: not checked.

## Directed cuts

Built for sm_03 (Race for the Kwaidan, the campaigns repo's `strikers/`):
an intro, a contact and a win cut written as beat sheets, shot by the
storyboard grammar as Spielberg (`grammar.py`, `direct.py solve`, then
`spec`). What the game and the builder gained for it:

- **Shots that follow.** A staged shot's `on` names its subject (a unit's
  or placed building's `id`, `"lance"`: the living player unit nearest the
  front, or in a contact cut `"contact"`: the enemy seen) and `front` what
  the camera's side is measured from. The keys are then in the subject's
  own frame: yaw 0 is the camera on the side of `front`, `at` is
  `[right, forward]` of the subject. The direction is taken once, as the
  shot starts (ABL `getCameraYaw(at, side)`); the subject's place every
  frame, or once for a held pose in the headset.
- **A voice line per shot**: `voice` beside the shot's kind.
- **Lift-off.** `lift = { building, from, to, effect }` draws a placed
  building higher and higher over the shot, gathering speed, with an effect
  at its foot (ABL `setObjectLift(id, height, effect)`). Only the drawing
  moves: its cells, its place and its saves stay on the ground, and it is
  drawn wherever its ground is. It works in the headset, where the ship
  moves and the camera does not. The effect needs the game's non-weapon
  effects option.
  A cut that gives the view back sets the building down again.
- **`aboard = true`** stops drawing the player's units to the cut's end
  (`setObjectHidden` now takes a unit, in movie mode only).
- **`end = "black"`** on a win or lose cut: the picture fades out in the
  last shot's final 2 s, the script lets the ending go as the fade starts,
  and the engine's 5 s countdown runs out in the dark. The results screens
  then come straight up: the objectives' panel is not drawn under a cut, so
  the engine does not wait for it once the picture is held faded out
  (`ControlGui::resultsDone`). To check an ending through to the results,
  walk it: `-uismoke "mainmenu,campaign+pick,mission+play,salvage,..."` with
  an autoplay mission; `mission+play` leaves the win to the mission's script.
- **`action = "held"`** (asked for after the first run in the headset,
  2026-12-16: a live contact cut took the player's hands off the fight for
  10 s): the battle stands still under the cut, units, shots, sensors and
  the mission's clock, while the camera, the script and the voices go on.
  The default of a contact cut; every other cut is `"live"`, which suits a
  bridge crossed or a gate passed. ABL `holdAction(on)`, over with movie
  mode at the latest and off in multiplayer; cuts are timed with
  `getCutTime`, which counts the held time too. Nothing lifts off in a
  held cut: its dust would hang still. A held cut also blinks rather than
  fades in the headset (`vr_fade`, 0.2 s; ABL `quickFade`, as `fadeToColor`
  takes whole seconds), and `after` names a line for the radio once the
  player has the battle back, so the cut itself can stay at about 3 s.
- **The controls come back with the view** (ABL `endMovieNow`): every cut
  used to end with `EndMovieMode`, which keeps movie mode, and so the
  player's hands off the battle, until the bars have slid away: as long
  again as the cut, up to 5 s, also in the headset, which draws no bars.
- **Open:** a save made during a cut (the Quest app sent to the background,
  then closed) loads without movie mode, the hold or the full-size view,
  while the script plays the cut on: the battle runs under it.
- **Full size from the tabletop** (asked for in the same run): a cut on the
  table is far too small, so in the first black the headset goes to the full
  size view, ahead being where the player faces, and back to the table, where
  it was, in the last (ABL `setCutView(on)`, `gos_SetVRCutView`). The
  player's own setting is not touched. A phone's tabletop stays as it is.
- **The cinematic camera** now draws every enemy unit, seen or not (a cut
  may show who is waiting; the script chooses what it looks at), does not
  drop a close subject whose feet are out of frame, and has the sky's ring
  round the camera, as the headset has. The ring is open above 27 degrees:
  a shot whose frame reaches past that shows black. `direct.py solve`
  raises the camera until it does not, on a mission's board.

## The spec format

```toml
[[cutscene]]
when = "start"            # "start", "win", "lose", or an objective id (when it succeeds)
voice = "th01_intro"      # optional: data/sound/th01_intro.wav, played as the cut starts
fly_in = { seconds = 8.0, over = "dish", orbit = 120.0, altitude = 1500.0, tilt = 50.0 }

[[cutscene]]
when = "dish"
look = { at = "dish", seconds = 6.0, orbit = 50.0, altitude = 900.0, tilt = 40.0 }
```

```toml
[[cutscene]]
when = "win"
staged = { seconds = 7.0, keys = [
  { t = 0.0, at = "extract", h = 10.0, tilt = 8.0, yaw = 230.0, dist = 260.0, fov = 45.0 },
  { t = 5.5, at = "extract", h = 14.0, tilt = 2.0, yaw = 170.0, dist = 140.0, fov = 35.0 },
] }
```

A cut of several shots (`[[cutscene.shots]]` is the same list):

```toml
[[cutscene]]
when = "win"
vr_join = "cut"           # optional: "cut" (default) or "fade", the headset's join
shots = [
  { staged = { seconds = 3.0, keys = [{ t = 0.0, at = "dish", h = 14.0, tilt = 50.0, yaw = 200.0, dist = 600.0, fov = 40.0 }] } },
  { look = { at = "extract", seconds = 4.0, orbit = 30.0, altitude = 700.0 } },
]
```

A shot that follows, and a lift:

```toml
[[cutscene]]
when = "contact"          # within = 250 (metres) and units = "a group" are optional
staged = { on = "contact", front = "lance", seconds = 2.5, keys = [
  { t = 0.0, h = 22.0, tilt = -1.0, yaw = 5.0, dist = 124.0, fov = 62.0 },
] }

[[cutscene]]
when = "win"
end = "black"
shots = [
  { voice = "sm_w3b", aboard = true, lift = { building = "ship", from = 40.0, to = 650.0 },
    staged = { seconds = 7.0, keys = [{ t = 0.0, at = [-1024, -9850], h = 130.0, tilt = -2.0, yaw = 172.0, dist = 1160.0 }] } },
]
```

One shot per cut, `fly_in`, `look` or `staged`, or a list of them in
`shots` (a fly-in only last). A staged key's defaults:
`h` 10, `tilt` 5 (below 0 looks up), `yaw` 0, `dist` 120, `fov` the
view's (on every key or none); the first key at `t = 0`; `seconds` the
last key's `t` if left out. `over` and `at` are an objective id
(its marker point) or `[x, y]`; `altitude` the distance (the engine caps
it at the maximum for the tilt, and keeps it above `AltitudeMinimum`);
`tilt` the view's own if left out. One cut for each `when`. Defaults:
fly-in 8 s, 90 degrees, 1500; look 6 s, 45 degrees, 900.

## Next steps

1. Poses and hidden objects in the spec (`direct.py spec` drops them); the
   multi-shot join judged in the headset (hard cut or `vr_join = "fade"`).
2. VR: the cut on a panel (held views with fades are built).
3. More triggers (an area, a unit, a time) and holding the loss of the
   whole lance.
4. A shorter close for the bars after a cut that ends on the player's view.
5. Culling in a cut: `Camera::drawsAll` keeps everything in front of the
   cinematic camera, because the view cone (`cosHalfFOV`) stays the play
   view's and the bounds start at a unit's feet. A cone that follows the
   shot's lens and allows for the object's radius would draw less, and the
   sky could be marked never culled instead of set 50 ahead of the camera.
