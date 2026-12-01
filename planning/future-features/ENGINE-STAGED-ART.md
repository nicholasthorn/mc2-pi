# Engine-staged art: game screenshots restyled into motion-comic cutscenes

The user's idea (2026-12-01): use the game's own 3D mechs and maps as the
starting point for campaign art, then restyle them in the anime style, and
cut the stills into motion-comic cutscenes.

**Status (2026-12-01):** proved end to end on one beat (Thorin's intro3,
six angles, a 19 s clip), then directed: a storyboard solved into camera
angles and cut as a rough cut from the engine's frames. The engine changes
are in PR #203.
Every stage after the engine runs by hand or from prototype scripts in the
campaigns repo (`thorin/staged/`). Below: the pipeline as it should run,
what each stage does now, and the next steps to make it a tool.

## Why

Prompted art (Gemini, ChatGPT) drifts: a mech drawn from a text description
or a reference sheet is never quite the game's mech, the paint wanders, and
the ground is nowhere the mission goes. A screenshot of the real models on
the real map, in the mission's own paint (`paint` in the spec), fixes the
designs, colours and geography; the image model only changes the look.

## The look: motion comic, animatic

The user's chosen aesthetic for cutscenes (2026-12-01): a motion comic or
animatic, not full animation. Strong, consistent keyframes and camera work
carry it, which is what staging gives (the same mechs, paint and ground in
every frame), and it extends what `scripts/build_media.py` already does
(pans and zooms over stills, captions, radio cards):

- **Cuts between angles** of one staged scene: several camera positions,
  the same units, restyled with the same style line and references.
- **Parallax:** split a restyled still into layers (sky, background,
  mechs, foreground) and move them at different speeds; the engine can
  render the layers separately (units alone, terrain alone) so the masks
  come free.
- **Small motion on a still:** muzzle flashes, smoke, a searchlight sweep,
  a cockpit light, as overlays.
- **Panels:** a comic-page layout for briefings, with the map as one panel.

An image-to-video model could animate a single restyled keyframe for a
short beat; restyling every frame of a video separately would flicker.

## The pipeline

A cutscene line in `movies.txt` that names a staged scene goes through
seven stages. Each writes files the next reads (in the campaign's
`media/staged/<scene>/`), so any stage can be redone alone. Direction comes
first and is reviewed twice before anything goes to an image model: as
text (the storyboard), then as a rough cut of the engine's own frames.

| # | Stage | In | Out | Now | Status |
|---|---|---|---|---|---|
| 1 | Storyboard | the lines, the beat, `looks.txt` | board: shots in film terms | by hand (`intro3_board.toml`) | proved |
| 2 | Solve and shoot | board, scene spec | candidate angles, `shot`, `plate`, candidate sheet | `direct.py solve`, `stage.sh`, `direct.py check` | proved |
| 3 | Rough cut | picked candidates, moves, voices | an animatic from engine frames | `direct.py cut`, `cut_clip.py --cut` | proved |
| 4 | Restyle | approved shots, style reference | `r<N>.png` | ChatGPT through Chrome, one chat | proved, manual |
| 5 | Layers | shot, plate, restyle | `fg<N>.png`, `bg<N>.png`, check sheet | `layers.py` (OpenCV) | proved |
| 6 | Cut | the rough cut's list, restyled layers | the movie | `cut_clip.py --cut` (H.264) | proved, not yet MPEG-1 |
| 7 | Check in game | the movie | seen on PC and Quest | | not done |

A person approves the storyboard (1) and the rough cut (3); the rest is
tools, and the restyle a site in the browser.

**1. Storyboard.** Written from the lines the cutscene plays under, before
any staging: per line one to three shots, each in film terms: type
(establishing, wide, medium, close, hero low), subject, which side of the
subject the camera stands (degrees from its front), how much of the frame
height the subject fills, where it sits, the camera move in the cut, the
seconds (the line sets them) and what the shot should feel like. Editing
rules kept across the board: every camera on one side of the line the
units face along (here the west side, so screen direction holds); each
cut changes the shot size or swings the camera 30 degrees or more. The
scene spec beside it places the units (map, positions, rotation, paint);
the board names them and lists map objects to hide (`hide`: part ids from
the catalogue).

**2. Solve and shoot.** `direct.py solve` turns each shot into engine
camera angles, three candidates (the side swung either way), with a model
of the engine's projection checked against a calibration run (feet
predicted on the measured pixel row) and unit sizes from it (Werewolf
36 m, Bushwacker 43 m, searchlight cones included). `stage.sh` builds the
scene and the plate (the same map with the units away), writes both camera
scripts (movie mode, each angle held 1 s, `setObjectHidden` for the map's
marker) and shoots both in two `-bench` runs, 15 angles in about 30 s.
`direct.py check` measures each candidate from the plate difference: the
subject's size and how much of its box it fills (low: something in front),
and a cut-off flag; then a sheet, one row per shot, three candidates each.
Picking is by eye with those numbers: here s1b, s2b, s3c, s4b, s5a.

**3. Rough cut.** `direct.py cut` takes the picks: the engine frame as the
still, the true clean plate as the ground layer, the frame masked by the
plate difference as the mechs' layer, and the board's moves and seconds;
each line's voice starts on its first shot. `cut_clip.py --cut` makes the
animatic: the whole direction (angles, order, timing, moves, parallax) to
judge before a single restyle. Changing a shot is a board edit, a 30 s
shoot and a new cut. The same cut list cuts the final once the stills are
restyled.

**4. Restyle.** Only the approved shots. One chat per scene: the first
with the campaign's style reference (`intro1.png` here) and the shared
style line, "keep the composition, the camera angle and the machines
exactly; do not add or remove machines"; each later one alone, "exactly
as you painted the first image". Download with the site's button. When
one comes back reframed (it did under a big placeholder sky), give the
framing in numbers. Characters (Christifori) still come from their
reference sheets.

**5. Layers.** The plate difference is the mechs' mask; registered to the
restyle (SIFT, a RANSAC similarity transform, then GrabCut against the
painting, the union of the two kept), it cuts the restyle into the mechs
(`fg`) and the ground with them painted out (`bg`). A check sheet shows
each mask before and after.

**6. Cut.** The rough cut's list over the restyled layers: on layered
shots the mechs take all of the camera's pan and push and the ground 45%,
which is the parallax. Dissolves, the voices, captions as now, and the
stock movie format (MPEG-1 and MP2, 960x540) for the game.

**7. Check in game.** The movie played where the campaign plays it (the
intro's PreVideo, the ending), on PC and on the Quest.

## Next steps

In order; each is a PR or a commit of its own.

1. **Land what exists.** #202, then #203 (CI, `/simplify`,
   `/code-review high`). Push the campaigns repo's `staged-art` branch and
   merge it, so the scene, board, scripts and frames are kept.
2. **Close the loop on framing.** The solver models a unit as a cylinder,
   which over-reaches close up: the hero-low shot asked 0.85 of the frame
   height and got 0.60. After the shoot, scale each candidate's distance
   (and aim) by what `check` measured and reshoot once. Teach `check` that
   a close-up is meant to be cut off, and ignore far-off lighting changes
   in the establishing shot's mask.
3. **Board and scene in one file, and the tools in the engine repo:**
   `scripts/stage_scene.py` (solve, write the ABL, build and shoot scene
   and plate, check, cut list), unit tests for the solver (projection
   against the calibration numbers) and the ABL writer, as
   `test_build_mission.py` does for missions. Calibration once per unit
   type, kept in a table.
4. **Paint player units from the spec.** In single player they wear the
   prefs' colours and ignore `paint`: a builder flag, or a part key the
   engine honours, so a scene needs no prefs editing. Document the
   0xAABBGGRR order in `build_mission.py`'s docstring.
5. **`scripts/stage_layers.py`**: `layers.py` in the engine repo, OpenCV
   optional (a venv, set up in the media skill), a unit test on a
   synthetic pair of known shift and scale; warnings for a mask under 1%
   or over 60% of the frame, or under 12 inliers.
6. **A `staged` kind in `build_media.py`**: a `full` movie's lines cut from
   a scene's cut list in place of `kenburns`, captioned, into the same
   MPEG-1 movie as prompted stills. Then stage 7: watch it in game, PC and
   Quest.
7. **Direction help:** a short shot vocabulary and the editing rules in
   the media skill, with intro3's board as the example; `check` to flag a
   cut that breaks them (screen side, size change, angle change).
   Storyboard drafting from the lines is a design-stage job for
   `/mc2-campaign-media`.
8. **Restyle prompts in `shots.txt`**: a `staged` line per scene with the
   reference and prompts used. Try asking the model for each frame
   without the machines, as a clean background in place of the inpaint.
9. **Poses.** The mechs only stand. Try the part's `gestureId` (the
   shutdown and power-up the beat wants, commented out in
   `Mission::createPartObject`; a parked mech may read as kneeling, for
   end1's surrender), and orders timed to the shot frame for walking and
   firing.
10. **Stage the other Thorin beats**: intro3 for real (Christifori from
    his sheet), end1 (Blucher's Atlas under a white flag, outside the fort
    on mc2_21), then any briefing that would read better as a scene.
11. **Motion on stills**: muzzle flashes, a searchlight sweep, smoke, as
    overlays placed from the engine's own frame.

## Proof of concept (2026-12-01): it works

Thorin's intro3 beat (the militia lance, Werewolf and two Bushwackers in
olive drab, in a forest clearing the night before the revolt), staged,
shot from five angles, restyled and cut into a 16 s motion-comic clip;
a second pass added a sixth angle looking up, registered the layer masks
and moved the layers with the camera (19 s).
The scene, scripts, frames before and after, and the clip are in the
campaigns repo, `thorin/staged/` (branch `staged-art`), with the recipe.

**Verdict:** the restyles kept every machine's design, pose, paint and
position, and the camera angle, in all five shots; one chat with one style
reference gave five frames that look like the same scene. That is the
consistency prompted art never had (the prompt-only intro3 shows three
invented mechs). The 2001 models are low-poly and the restyle hides it.
The clip, with parallax from engine masks, reads as a motion comic.

### Staging

- **Scene:** an ordinary spec for `scripts/build_mission.py`: units at
  free coordinates with `rotation`, one far-away `reach` objective with
  `marker = false` so the mission never ends, then the builder's
  `<id>.abl` replaced by a camera script. Building and validating take
  seconds.
- **Map and time of day:** the lighting comes with the map (its `Cameras`
  block); mc2_19 is a night map with pines round the player's start. Map
  buildings stay: mc2_19's Extraction Marker (a green ring on the ground)
  sat behind the lance and the cameras had to look away from it.
- **Paint:** player units in single player ignore the spec's `paint` and
  wear `BaseColor` and `Highlightcolor` from `options.cfg`
  (`Mission::createPartObject`, `code/mission.cpp`); colours there and in `paint`
  are read as 0xBBGGRR (0xAABBGGRR for `paint`), so the yellow default
  shows as cyan. The shot script sets the prefs to olive drab.
- **Facing:** `rotation = 180` faces north.
- **Camera (ABL):** `setCameraPosition([x, y, h])` is the point looked at
  (the engine puts it on the ground and ignores h, except for a free
  camera, below); `setCameraRotation([tilt, yaw,
  distance])`, tilt above the horizon, yaw 0 putting the camera north of
  that point looking south, 90 west, 180 south; `setCameraZoom(fov)`.
  `SetMovieMode` hides the interface and slides a letterbox in over 5 s
  (15% of the height top and bottom), so a 1600x1280 window gives a
  1600x896 (16:9) picture.
- **Three engine limits, fixed for staging:** the camera tilts itself up
  until it is 200 m above the ground, and its near plane is 100 to 400 m,
  which clipped the ground in front of a low camera into blue voids;
  `MC2_FREE_CAMERA=1` turns the tilt check off (as the debug key
  Ctrl+Alt+[ does) and pins the near plane at 20 m. The camera's distance
  is floored by `AltitudeMinimum` in the game directory's `system.cfg`
  (560 as shipped, the engine allows 110). And the check's loop never
  ended when no tilt was high enough (a hang found here): now it stops at
  88 degrees.
- **Looking up:** with `MC2_FREE_CAMERA=1`, `h` raises the point looked
  at that far above the ground, and a tilt below zero looks up at it: the
  Werewolf towering against the sky from 90 m, aiming 25 m up, tilt -15,
  field of view 60. Below the eye the near plane still cuts a strip of
  ground and the engine's sky dome shows its edge; the restyle paints over
  both.
- **Map objects in the way:** ABL `setObjectHidden(partId, true)` keeps a
  building or terrain object out of the world render (it stays in play;
  not saved): mc2_19's Extraction Marker, part 71257 in the catalogue, is
  gone from a camera pointed straight at it.
- **Clean frames:** movie mode now hides unit bars, selection brackets and
  labels (`Appearance::toEye`); before, every player mech had brackets and
  a health bar.
- **Shots:** `MC2_SHOT_FRAME` takes a list (`210,270,...`), one TGA per
  frame, so one `-bench` run (fixed step, deterministic) shoots every
  angle: about 12 s under llvmpipe for seven angles at 1600x1280.
- **Layers for free:** a second run of the same scene with the units moved
  away (the clean plate) renders the same terrain and trees pixel for
  pixel; the difference, thresholded, grown and feathered, is a mask of
  the mechs and their searchlight cones. Scaled straight onto the
  restyled image it sat too high: the model moves things when it repaints
  (38 px down in the front shot, 55 px and 6% bigger in the close-up, and
  it reframed the look-up shot by 17%). So `thorin/staged/layers.py`
  (OpenCV) registers it: SIFT features on and around the mechs in the
  engine shot, matched in the restyle, a similarity transform fitted with
  RANSAC (12 to 46 inliers; the side view found only 4 and stayed as it
  was), then GrabCut against the painting to follow redrawn outlines; the
  mechs' layer takes the union of the two (GrabCut alone trimmed a missile
  box off).

### Restyle

ChatGPT through Chrome, one chat: the first screenshot plus `intro1.png`
for the style, the shared style line, "keep the composition, the camera
angle and the machines exactly ... do not add or remove machines"; then
each other angle alone, "repaint it exactly as you painted the first
image". About a minute each, 1672x941, no refusals. It added a moon,
cloud, mist and wet ground, and warmed the searchlights; it kept the
geometry. Low cameras left the picture's lower half empty ground, which the
model filled with grass and puddles. The look-up shot, with the engine's
placeholder sky over half the frame, came back reframed (mechs small, the
camera pulled back); one follow-up giving the framing in numbers ("fills
most of the frame height, feet at about 85%") fixed it.

### Motion comic

`thorin/staged/cut_clip.py` (ffmpeg): each still is a camera move, a pan
and a push. On five of the six shots the mechs are a layer of their own
(the registered mask as alpha) over the ground with the mechs painted out
(OpenCV inpainting), and the layers take the move in proportion to their
nearness: the mechs all of it, the ground 45%, so the mechs slide and grow
against the ground as the camera tracks or pushes. The first cut (v1)
only zoomed the mechs' layer further than the ground about the same
centre, which did not follow the camera's pans, and its unregistered
masks sat high. The inpainted ground is a smear; it shows only as thin
slivers at the mechs' edges, and a faint one beside the side view's
missile box. 0.4 s dissolves; the intro3 narration and Archer's first
briefing line over a filtered-noise wind bed. 19 s, 1280x720 H.264.

### Not done

- Poses: the mechs only stand (idle animation). Walking needs a move
  order and its own timing; firing needs a target. The engine's
  `gestureId` per part ("start shutdown and power up", commented out in
  `Mission::createPartObject`) could give the beat's power-up literally.
- People: Christifori is not in the engine; he still comes from his
  reference sheet, composited or prompted into a restyled frame.
- Unit-alone or terrain-alone passes inside the engine: the plate
  difference made them unnecessary for parallax. A sky layer was not
  separated (the restyle paints its own sky).
- A cleaner background layer: asking the image model to paint the same
  frame without the machines (its own clean plate) would beat inpainting,
  at the risk of it moving the ground.
- Only desktop GL under llvmpipe was used; nothing here touches GLES.

## Open questions

- Walking and firing poses: a scripted order timed to the shot frame?
- Screenshot quality on a GPU versus llvmpipe (llvmpipe was enough here).
- Would Gemini keep a screenshot's composition as well as ChatGPT did?
- A searchlight sweep or muzzle flash as an overlay on the restyled frame,
  placed from the engine's own effect positions.
