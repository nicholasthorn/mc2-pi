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
  subjects (intro3, end1: `campaigns/thorin/media/shots.txt`).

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

Video: restyle a few keyframes of a staged camera move and pan or crossfade
between them, or give a restyled keyframe to an image-to-video model;
restyling every frame separately would flicker.

## Open questions

- Can a staged mission pose mechs (walking, firing) or only stand them?
  Animation states are set by orders; firing needs a target.
- Screenshot resolution and quality under llvmpipe versus a GPU.
- Which image service keeps a screenshot's composition best.
