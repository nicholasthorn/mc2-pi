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

## Open questions

- Can a staged mission pose mechs (walking, firing) or only stand them?
  Animation states are set by orders; firing needs a target.
- Screenshot resolution and quality under llvmpipe versus a GPU.
- Which image service keeps a screenshot's composition best.
