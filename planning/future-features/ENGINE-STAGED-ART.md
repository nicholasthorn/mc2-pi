# Engine-staged art: game screenshots restyled into cutscene stills

The user's idea (2026-12-01): use the game's own 3D mechs and maps as the
starting point for campaign art, then restyle them in the anime style, for
stills and possibly cutscene video.

## Why

Prompted art (Gemini, ChatGPT) drifts: a mech drawn from a text description
or a reference sheet is never quite the game's mech, the paint wanders, and
the ground is nowhere the mission goes. A screenshot of the real models on
the real map, in the mission's own paint (`paint` in the spec), fixes the
designs, colours and geography; the image model only changes the look.

## What exists already

- **Placing units:** `scripts/build_mission.py` puts any unit at an exact
  position, rotation, variant and paint.
- **A camera:** mission ABL has `setCameraPosition`, `setCameraRotation`,
  `setCameraZoom`, `setCameraLookObject`, `setMovieMode` (`code/ablmc2.cpp`).
- **Screenshots, headless:** `scripts/bench.sh --scenario` runs scripted
  scenes with timed screenshots (`bench/README.md`); runs work under Xvfb and
  llvmpipe (`scripts/smoke.sh`).
- **Restyling:** ChatGPT through Chrome took attached images and kept the
  subjects (intro3, end1: `thorin/media/shots.txt` in the campaigns repo).

## Sketch

1. A shot spec: map, units (placement, pose, paint), camera (position,
   target, zoom), time of day if the map has it; built as a throwaway
   mission with a script that sets movie mode, frames the camera, holds
   the units, and quits after the screenshot.
2. Screenshot at a high resolution, no interface.
3. Restyle: the screenshot attached, the shared style line, "keep the
   composition and the machines exactly; repaint in this style"; characters
   still come from their reference sheets.
4. `scripts/build_media.py` takes the result as `art/<line>.png` as now.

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

## Proof of concept (2026-12-01): it works

Thorin's intro3 beat (the militia lance, Werewolf and two Bushwackers in
olive drab, in a forest clearing the night before the revolt), staged,
shot from five angles, restyled and cut into a 16 s motion-comic clip.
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

## Design: a `staged` movie kind in build_media.py

1. **A scene file** in the campaign (`media/scenes/<scene>.toml`): the
   mission-spec fields that matter (map, units with rotation and paint,
   an optional plate) plus `[[angle]]` entries: look-at point, tilt, yaw,
   distance, fov, look height, seconds on screen, and the 2D move to make
   over it (start centre and zoom, pan, push).
2. **`scripts/stage_scene.py`** builds it as a throwaway mission with
   `build_mission.py` (into a scratch game directory), writes the camera
   ABL from the angles (the generated form of `st_intro3.abl`), sets the
   prefs (resolution, paint, AltitudeMinimum), runs one `-bench` run with
   `MC2_FREE_CAMERA=1` and the frame list, then the plate run, and writes
   `media/staged/<scene>/shot<N>.png` and `plate<N>.png`.
   Player paint goes through the prefs until the builder can paint player
   units (`resetPaintScheme` reading the part's colours when a flag says
   so).
3. **Restyle stays by hand** (a site, signed in, through Chrome): the
   files land as `media/staged/<scene>/r<N>.png`; `shots.txt` gets a
   `staged` line per scene with the style reference and the prompt used.
4. **Layers** after the restyle: `layers.py`'s registration and GrabCut
   write `fg<N>.png` and `bg<N>.png` (needs OpenCV; a shot without them
   is cut as one layer).
5. **`movies.txt`**: `th_intro | staged | <scene> | intro1 intro2 intro3`
   style rows, or a line written `intro3@<scene>` inside a `full` movie,
   so one cutscene can mix prompted stills and staged angles. The builder
   uses `cut_clip.py`'s segment code (two-layer zoompan with the mask) in
   place of `kenburns` for those lines, with the line's voice setting the
   length, and keeps captions and the MPEG-1 output as now. An angle's
   move (pan, push) lives in the scene file next to its camera, so the 2D
   move can continue the 3D one.
6. **Checks:** the shot script fails on a frame with no screenshot; a
   mask covering under 1% or over 60% of the frame is a warning (a unit
   off screen, or the plate run differing).

## Open questions

- Walking and firing poses: a scripted order timed to the shot frame?
- Screenshot quality on a GPU versus llvmpipe (llvmpipe was enough here).
- Would Gemini keep a screenshot's composition as well as ChatGPT did?
- A searchlight sweep or muzzle flash as an overlay on the restyled frame,
  placed from the engine's own effect positions.
