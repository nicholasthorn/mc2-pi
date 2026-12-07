# Engine-staged art: motion-comic cutscenes from the game's own frames

The user's idea (2026-12-01): use the game's own 3D mechs and maps for
campaign cutscenes, staged and shot in the engine and cut as a motion
comic; at first restyled in the anime style by an image model.

**Status (2026-12-01):** proved end to end on one beat (Thorin's intro3,
six angles, a 19 s restyled clip), then directed: a storyboard solved into
camera angles, framed by a measure-and-correct loop and cut from the
engine's own frames; run again on the testbed's airfield (a day map, a
building as a subject) from its own storyboard. **Decision (the user,
2026-12-01): the engine-frame cut is good enough; the image-model restyle
is parked.** It costs minutes of browser work per shot and a site
subscription, while a scene now goes from storyboard to cut in about a
minute of machine time; the restyle stays documented as an optional pass,
and a layered restyle (below) makes its parallax clean when it is used.
The engine changes are in PR #203; the tools are prototypes in the
campaigns repo (`thorin/staged/`). Below: the pipeline, what each stage
does now, and the next steps to make it a tool.

## Why

Prompted art (Gemini, ChatGPT) drifts: a mech drawn from a text description
or a reference sheet is never quite the game's mech, the paint wanders, and
the ground is nowhere the mission goes. A screenshot of the real models on
the real map, in the mission's own paint (`paint` in the spec), fixes the
designs, colours and geography; with the restyle parked, the cutscenes
look like the game the player is playing, which is also consistent.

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
the stages below. Each writes files the next reads (in the campaign's
`media/staged/<scene>/`), so any stage can be redone alone. Direction comes
first and is reviewed twice: as text (the storyboard), then as a cut of
the engine's own frames, which is now the movie itself. Stages 4 and 5
(restyle, restyled layers) are parked and optional.

| # | Stage | In | Out | Now | Status |
|---|---|---|---|---|---|
| 1 | Storyboard | the lines, the beat, `looks.txt` | board: shots in film terms | by hand (`intro3_board.toml`) | proved |
| 2 | Solve and shoot | board, scene spec | candidate angles, `shot`, `plate`, candidate sheet | `direct.py solve`, `stage.sh`, `direct.py check` | proved |
| 3 | Rough cut | picked candidates, moves, voices | an animatic from engine frames | `direct.py cut`, `cut_clip.py --cut` | proved |
| 4 | Restyle (parked) | approved shots, style reference | `r<N>.png` | ChatGPT through Chrome, one chat | proved, manual; parked |
| 5 | Layers (parked) | shot, plate, restyle | `fg<N>.png`, `bg<N>.png`, check sheet | `layers.py` (OpenCV) | proved; only for a restyle |
| 6 | Cut | the cut list, engine layers (or restyled ones) | the movie | `scripts/build_media.py` (a full movie's detail names the cut) | built: MPEG-1 as the stock movies |
| 7 | Check in game | the movie | seen on PC and Quest | | not done |

A person approves the storyboard (1) and the cut (3); the rest is tools.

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

The framing loop: `solve --fix` takes each candidate's measured error back
off its targets (size scaled by asked over got, the centre shifted by the
miss; for a close-up only the top edge, as its bottom is meant to be off)
and the board is shot again; `best` keeps, per candidate, the round that
scored better, since a mask that catches a second mech or a lit patch can
make a correction worse. On the testbed the second round hit the hero
shot's 0.85 and the medium's 0.50 exactly. Three engine limits surfaced on
the way, now handled for the free camera: the camera's distance floor of
110 m (`AltitudeMinimum`; 25 m with `MC2_FREE_CAMERA`), and units culled
when their base point is off screen, which emptied every close-up of its
subject (`MC2_DRAW_ALL=1`, made for VR, turns that off; `shoot.sh` sets
it; no mirrored objects showed in these shots). A subject can also be a
map building, a `[points]` entry with a position, size and facing (the
testbed's hangar); the mask cannot measure those (the plate has them too),
so they are shown and not corrected, and the camera keeps 1.3 radii out of
any subject.

**3. Rough cut.** `direct.py cut` takes the picks: the engine frame as the
still, the true clean plate as the ground layer, the frame masked by the
plate difference as the mechs' layer, and the board's moves and seconds;
each line's voice starts on its first shot. `cut_clip.py --cut` makes the
animatic: the whole direction (angles, order, timing, moves, parallax) to
judge before a single restyle. Changing a shot is a board edit, a 30 s
shoot and a new cut. The same cut list cuts the final once the stills are
restyled.

**4. Restyle (parked).** Only the approved shots. One chat per scene: the first
with the campaign's style reference (`intro1.png` here) and the shared
style line, "keep the composition, the camera angle and the machines
exactly; do not add or remove machines"; each later one alone, "exactly
as you painted the first image". Download with the site's button. When
one comes back reframed (it did under a big placeholder sky), give the
framing in numbers. Characters (Christifori) still come from their
reference sheets.

**5. Layers (parked, for a restyle only).** The plate difference is the mechs' mask; registered to the
restyle (SIFT, a RANSAC similarity transform, then GrabCut against the
painting, the union of the two kept), it cuts the restyle into the mechs
(`fg`). For the ground (`bg`), restyle the engine's clean plate too, in
the same chat ("the same picture without the machines"), and register it
to the full restyle (`plate_layers.py`); inpainting the mechs out of the
full restyle (`layers.py`) is the fallback, and smears. A check sheet
shows each mask before and after.

Tried on intro3's wide shot (2026-12-01): the restyled plate matched the
full restyle almost exactly outside the mechs (384 of 489 features in
agreement, a 2 px shift, 0.2% scale; a mean difference of 7 in 255, 1%
of pixels off by more than 40; the heat map lights only the mechs and
their beams). Under the same camera move the inpainted ground showed dark
smears beside the mechs; the restyled plate showed clean ground. The
plate lacks the searchlights' pools of light on the ground, which travel
with the mechs' layer (the mask holds the beams). Cost: two restyles a
shot instead of one. More layers (a tree in front of the mechs) come the
same way: a plate with the near objects hidden (`setObjectHidden`), or the
engine's depth buffer saved with the screenshot (desktop GL only; GLES
cannot read depth back), each layer restyled in the same chat.

**6. Cut.** `scripts/build_media.py`: a `full` movie in `movies.txt` whose
detail names a staged cut (a directory in the media directory, from
`direct.py cut`) makes the lines that cut plays under from its shots, the
line's voice length shared between them, captioned as stills are; the
other lines stay stills, so one movie mixes both (Thorin's `th_intro`:
intro1 and intro2 painted, intro3 staged). The cut list over the engine layers (the frame masked by the
plate difference, over the plate itself), or over restyled ones: on layered
shots the mechs take all of the camera's pan and push and the ground 45%,
which is the parallax. Dissolves, the voices, captions as now, and the
stock movie format (MPEG-1 and MP2, 960x540) for the game.

**7. Check in game.** The movie played where the campaign plays it (the
intro's PreVideo, the ending), on PC and on the Quest.

## Direction: making a scene land

The pipeline can now put any shot on screen. What makes a cutscene
compelling is the choice and order of shots, and that has rules a
storyboard can follow. These are the levers, from the beat down to the
frame, with what each director or form is known for, as levers we have
(none of this copies a film; these are ways of looking).

### The beat comes first

- **What changes.** A scene earns its place when something is different
  at its end: Archer decides, the lance moves, Blucher kneels. Write the
  change in one line before any shot (the board's `feel` per shot, and a
  `turn` for the scene).
- **Whose scene.** One point of view per scene: the lance's (we stand with
  them, low, close), the enemy's (we watch them from the treeline, long
  lens, the lance small), or the narrator's (wide, distant, above). Mixing
  them blurs the feeling.
- **Setup, turn, release.** Even a 15 s beat has three parts: show where
  we are (wide, still), turn (the closest, strongest shot, on the key
  word of the line), let it settle (a wider shot, a held frame, silence).
- **Contrast does the work.** Scale (a tiny lance in a wide forest, then a
  mech filling the frame), light (dark, then a searchlight), sound (wind,
  then a voice), pace (long holds, then quick cuts).
- **Withhold, then reveal.** Hold the subject back: a beam in the trees,
  a shadow, a foot, before the whole mech; the last shot answers the
  first.
- **Rhythm.** Shot lengths are music: steady for calm, shortening into
  the turn, a long hold after it. The voice line sets the beat; a cut on
  the line's key word lands it.
- **Images that repeat.** A motif across the campaign (the searchlights
  as the militia's will; the moon as someone watching; Blucher's grey)
  makes later scenes mean more for free.

### Shot structure: the grammar

A feeling is made by a handful of choices per shot, and each has a known
effect. `thorin/staged/grammar.py` names them and turns a beat sheet into
a board that direct.py solves, so a shot is written as what it is for and
the camera follows:

| Choice | Values | What it does |
|---|---|---|
| Scale | extreme wide, wide, full, medium, close, extreme close, insert | how much of the subject, so how much of the world: wides say where and how small, closes say who and how much it matters; an insert is a detail (the arms and weapons, cut top and bottom) |
| Height | worm, low, eye, high, bird | below the subject it towers (power, awe); above it, it shrinks (vulnerable, watched); eye level is neutral |
| Lens | wide (62 degrees), normal (40), long (26) | a wide lens close in stretches space and makes a near thing loom; a long lens far off flattens space, stacks the background behind the subject and isolates it |
| Side | front, three quarter, profile, back | front confronts; three quarter is the most solid; profile watches; back follows, or shows what the subject sees |
| Composition | centre, thirds, edge, symmetric, depth | centre is direct and static; thirds with lead room (space on the side it faces) feels natural and going somewhere; edge, small in negative space, isolates; symmetric is order, power, menace; depth looks past a near unit at the subject (the camera stands behind it), which layers the frame and withholds |
| Headroom | tight, normal, loose | tight presses; loose leaves sky, and the subject feels smaller under it |
| Roll | degrees | a tilted (Dutch) frame: unease, a world off balance (done in the cut; the engine camera has no roll) |
| Light | any, back, front, side, silhouette | where the sun (or moon) is: the camera looks into it for rim light and a dark face, a silhouette darkens the subject to a shape (in the cut); from the map's `LightDirYaw`, the camera facing it at rotation `LightDirYaw + 135` (the engine's sunset tint); overrides the side |
| Move | hold, drift, push slow, push, push fast, pull, track, pan, tilt up, reveal, arc, crane up, crane down, dolly zoom | a push in is attention and rising feeling; a pull out reveals or leaves; a hold is a stare; a tilt up measures height; a reveal pans from beside the subject onto it; an arc swings round it (it holds, the ground slides the other way); a crane rises or sinks; a dolly zoom holds the subject while the ground swells behind it (vertigo, unease). A camera that turns (pan, tilt) moves both layers together; one that travels gives the ground less of the move than the mechs (parallax), and an arc or dolly zoom gives the ground a move of its own (`bg_push`, `bg_pan` in cut.json) |
| Length | seconds | long holds weigh and calm; short shots press; a shot is as long as its line needs, shared out by role |
| Join | cut, dissolve, wipe | a hard cut is now; a dissolve is time and memory; a wipe is the serial's next place |

What each feeling asks for, before a director (`FEELINGS`):

| Feeling | Scale | Height | Lens | Side | Composition | Move |
|---|---|---|---|---|---|---|
| Calm (the setup) | extreme wide | high | normal | three quarter | thirds, loose | drift |
| Anticipation | wide | eye | normal | three quarter | thirds | push slow |
| Awe | full | worm | wide | three quarter | centre, tight | tilt up |
| Resolve | close | eye | long | three quarter | centre, tight | push slow |
| Dread | wide | eye | long | profile | edge, loose | push slow |
| Isolation | extreme wide | high | normal | profile | edge, loose | hold |
| Urgency | medium | low | wide | three quarter | thirds, roll 9 | track |
| Menace | full | low | wide | front | symmetric, tight | push slow |
| Intimacy | close | eye | long | three quarter | thirds | hold |
| Departure | wide | eye | normal | back | thirds, loose | drift |
| Power | full | low | wide | three quarter | centre, tight | crane down |
| Vulnerability | wide | high | normal | three quarter | edge, loose | pull |
| Tension | close | eye | long | three quarter | thirds, tight | push slow |
| Unease | full | eye | wide | three quarter | edge, roll 7 | dolly zoom |
| Energy | medium | low | wide | three quarter | thirds | arc |
| Chaos | medium | low | wide | front | edge, tight, roll 14 | push fast |
| Mystery | wide | eye | long | back | depth | hold |
| Revelation | full | eye | normal | three quarter | thirds | reveal |
| Objectivity | wide | eye | normal | profile | centre | hold |
| Subjectivity | medium | eye | normal | back | thirds | push slow |
| Elegance | full | eye | normal | front | symmetric | crane up |
| Melancholy | extreme wide | high | long | back | edge, loose, backlit | pull |

The second twelve follow the intents of
[scene.p10node.org](https://scene.p10node.org/intents) (what the audience
should feel, worked back to the shot), as far as an engine still and a 2D
move over it can play them. A feeling keeps the choices that make it
(`keep`: the reveal of a revelation, the foreground of a mystery, the
roll of chaos) whatever the director's habits.

Kinds of shot (`KINDS`), set on a beat, keep their grammar whoever
directs: an **insert** (a detail cut into the scene: the arms, side on,
eye level) and a **reaction** (the one a moment happens to: close, long
lens, still).

Two cutting rules hold on every board. The **180-degree rule**: the
camera stays on the subject's left, so screen direction holds (only
`light` and `depth` place it elsewhere). The **30-degree rule**: two shots
of the same subject cut together change size by two steps or swing 30
degrees or more, or the cut reads as a jump; `continuity()` swings the
second 35 degrees, or on a symmetric frame cuts in along the axis. It
found jump cuts in three of the six directors' intro3 boards (Spielberg's,
Lucas's and Kubrick's first two shots were the same frame twice).

### Each director a grammar

A director is a consistent bias over those choices: what they do to
every shot, what they do at each role of the scene (setup, build, turn,
release), how they share out time and how they join shots (`DIRECTORS`).
The same beat sheet through each gives a different board:

| | Every shot | Setup | Turn | Pace | Joins, look |
|---|---|---|---|---|---|
| Spielberg | thirds with depth, one step more push | wide, eye level, pushing in | one step lower, wide lens, push | unhurried; the release lingers | 0.8 s dissolves; bloom, warm lights in blue haze |
| Nolan | dead centre, normal lens, half the move | extreme wide, still | medium, low, square on, slow push | short, even shots | hard cuts; 2.39, cold, hard contrast |
| Leone | still camera | extreme wide, the lance small at the edge | extreme close, long lens, profile | wides held long, the turn snaps short | hard cuts; 2.39, amber, crushed, grain |
| Kubrick | symmetric, straight on, wide lens, slow steady push | wide, eye level | full, low | long, even | hard cuts; 1.85, clean, cool |
| Lucas | centred, never above eye level, tracking | extreme wide (where we are) | full, low | brisk | wipes; rich colour |
| Noir (Sin City) | still | high, from behind, at the edge | worm, wide lens, tilted 12 degrees | even | hard cuts; black and white, beams pure white |

A beat sheet line (`intro3_beats.toml`) carries only line, words,
subject, role and feeling, plus `force` for a choice no director may
change (a story point, such as "we must see all three"), `kind` and
`foreground` (the unit a depth shot looks past). The sheet's `sun` is the
map's light direction. `intro3_intents.toml` is intro3 again through the
new choices. The design stage
writes the beat sheet; the director is a campaign's (or a scene's) choice.

Limits found on the way: a mech has no eyes, so its tightest readable
frame is the cockpit and shoulders (the top 30%); tighter is a slab of
armour. A forest map hides an extreme wide at eye level behind trees:
wides go high. A long lens needs a clear line over a long way, which
clearings rarely give. The new moves are 2D moves over one engine frame
and its plate, so an arc or a crane is the look of one (the layers
sliding against each other), not the camera travelling: a mech does not
turn to show its other side.

Filmed shots (2026-12-07) are the real thing: each move also has a
`path` for the engine's camera (dolly, lens zoom, truck, rise, orbit,
turn, tilt; a dolly zoom narrows the lens as it pulls back, a reveal ends
on the board's framing). `direct.py path` writes the shot's camera script,
keys every 0.2 s joined by straight lines, the shots one after another
with half a second's hold after each cut; one `-bench` run shoots every
frame (`MC2_SHOT_FRAME` takes the whole list, 30 fps, the fixed step), a
second the plate when a shot is a silhouette (its mask frame by frame),
and `direct.py film` makes each shot a clip. No engine change was needed.
`build_media.py` plays a filmed shot (`clip` in cut.json) as it is, its
last frame held if the line gives it longer. The intro3 intents board
filmed this way took about 80 s to shoot in WSL (llvmpipe) for 16 s of
cut. Found on the way: a push on a depth shot is a lens zoom, as a dolly
goes through the foreground; and a camera that turns or looks up sees
past the engine's cloud layer into black, which the 2D cut never showed
(the painted sky of `style_cut.py` is per still; filmed shots need it per
frame, turning with the camera; not done).

### Ways of looking

- **Spielberg: wonder and faces.** The reaction before the reveal (a face
  looking up, then what it sees); slow pushes in; light through haze and
  backlight (beams, the moon); low angles for awe; long dissolves.
  Levers: hero low, push, bloom on lights, 0.8 s dissolves. Faces: we have
  no pilots in the engine; a cockpit close-up or a portrait card stands in.
- **Lucas: the adventure serial.** Clear geography from wide vistas;
  balanced, often centred frames; cuts on movement; screen wipes between
  places; brisk pace; rich colour. Levers: wipes, wides, centred places,
  short holds, a warm full grade.
- **Nolan: scale and pressure.** A wide frame (2.39); cold, desaturated,
  hard contrast; low angles; hard cuts on sound; a ticking clock and
  cross-cutting between two places; a low drone under the scene. Levers:
  letterbox, cold grade, hard cuts, slow pushes, cross-cut boards.
- **Noir and Sin City.** Hard black and white; silhouettes against light;
  one colour kept; rain; first-person narration in captions. Levers: the
  noir grade (the beams and moon become pure white against black), mc2_19
  brings rain, narration boxes.
- **Comic book.** The page is the camera: panel size is time and weight,
  a splash panel for the big moment, gutters for time passing, caption
  boxes for narration; the reader's eye moves left to right, top to
  bottom. A motion comic glides panel to panel, and parallax inside a
  panel brings it alive. Levers: page layouts (3 panels a page here), the
  glide, the comic treatment, caption boxes.
- **Anime OVA (Osamu Dezaki, Mamoru Oshii).** Born from limited
  animation, so made for stills: the "postcard memory" (the peak frozen
  as a painted still), a triple take (the same push repeated, closer each
  time), split screens, light flares on metal; Oshii's long silent holds
  of rain and machines at rest. Levers: a freeze-frame treatment, repeated
  pushes, split panels, holds.
- **Others worth borrowing.** Ridley Scott (smoke, backlight, machines in
  silhouette); Kubrick (one-point, symmetric perspective for menace);
  Leone (extreme close-ups against extreme wides, long stares, then
  sudden action).

### Generating it

1. **A style per campaign, a feeling per scene.** The board names both; a
   style is a preset of grade, frame shape, joins, pace and caption style
   (`style_cut.py`'s `STYLES`), a feeling a preset of shot types, sides,
   sizes and moves (the table above).
2. **The design stage writes the beat sheet**: per scene, the change, the
   point of view, setup, turn and release, the motif; then the board from
   it, by the grammar. A person approves the board as text, then the cut.
3. **Sound is half of it.** Silence before the turn, a sting on the
   reveal, a drone for dread. Music and effects stems are the next lever
   (radio static and wind exist).

### Tried on intro3 (2026-12-01)

The same five shots cut seven ways (`thorin/staged/style_cut.py`): the
engine as it is; a painted sky; Nolan (2.39, cold, hard cuts, less move);
Spielberg (bloom, long dissolves, more push); Lucas (wipes, rich colour);
noir (black and white, the beams and moon pure white); and comic pages
(three panels a page, captions, the glide). Painted sky and grades take
seconds a shot. The comic is the most different, and its panels hide the
engine's low detail best; noir reads strongly at night; Spielberg's bloom
suits the searchlights.

Made possible on the way:
- **Depth with every shot** (`MC2_SHOT_DEPTH=1`, desktop GL): the sky is
  where the depth is far and joined to the top of the frame; distant
  ground in the fog colour counts too. The searchlight beams write depth,
  so behind a beam the plate decides: where the plate is sky and the frame
  brighter, the painted sky gets the beam's light added back.
- **A painted sky** (procedural: gradient, cloud, moon, stars), the same
  on a frame and its plate so the layers match.
- **Night on a day map**: a spec's `lighting = "mc2_19"` takes that
  mission's light, fog, sky and weather. The searchlights come on and the
  units darken, but a day map's terrain has its light baked in and stays
  bright; a day-for-night grade (as film did it: blue, darker, the lights
  kept and bloomed) finishes the job.
- **Poses**: `setMechGesture` now poses live mechs for a free camera:
  parked (powering down, a crouch), standing (powering up), walking, and
  fallen forward or back (a fall, then it stands again: it is not
  disabled). Frames a second apart show each move as it happens: the
  power-up the intro3 beat wants is a sequence of stills.

### Directed five ways (2026-12-01)

intro3's beat sheet through Spielberg, Nolan, Leone, Kubrick and noir
(`thorin/staged/directors/`, clips and a sheet in `looks_test/directors/`):
five boards, each solved, shot twice (the second round corrected by the
first), the best candidate per shot taken by score, cut in the
director's look. About 5 minutes a director, all headless.

- **The grammar reads.** Without captions the five are told apart at a
  glance: Kubrick's three mechs in a row dead centre and the Werewolf
  straight on; Nolan's tiny lance in the trees, then a square-on low
  medium; Leone's lance lost at the edge of the frame, then a gun barrel
  filling it; noir's worm's-eye silhouettes, the tilted turn and a bird's
  eye release; Spielberg's push into the searchlights through the trees.
- **The forest frames shots by accident.** Spielberg's first two shots
  look through a trunk in the foreground: good here, but chance. The
  check scores the subject's fill, not what is in front; a foreground
  rule (allowed, wanted, or not) belongs in the grammar.
- **Leone's extreme close-ups are weak** on a mech: armour and a missile
  box, not a stare. A mech's "eyes" are its cockpit and its guns; the
  extreme close should pick a part (the cockpit, the gun arm) rather than
  the top of the height.
- **Composition is held only roughly.** The score is size and centre, so
  thirds and edge are where the solver aimed, not checked; and the map's
  edge (a dark band) showed in Kubrick's low wides.
- **Pace and joins carry as much as framing.** The same frames with
  dissolves and a lingering release (Spielberg) against hard cuts and a
  1.6 s turn (Leone) feel different before the pictures do.

### Restyled five ways (2026-12-01)

The five directed cuts through ChatGPT, one chat per director, the look
in the prompt instead of a grade (`thorin/staged/llm_cut.py`; frames,
clips and a sheet, engine against restyle, in `looks_test/llm/`). Parallax
is a director's choice: Spielberg and Kubrick move the camera into depth,
so their shots were restyled twice (the frame, then "the same picture
without the machines") and cut as layers; Nolan, Leone and noir hold
still or read as panels, so their shots are single pictures moving as a
whole. 35 images, five agents side by side in one Chrome, about 35
minutes, no refusals or limits.

- **The restyle is where the director's look lives.** Spielberg's gold
  beams in blue mist and light through the clouds, Nolan's cold real
  steel, Leone's amber metal and dusk, Kubrick's teal order, noir's ink,
  rain and red lights: each is far past what a grade does to the engine's
  frames, and the five are as far apart as the directors.
- **The framing survives.** Every image kept its shot's composition, the
  mechs' places and poses, and the camera; the directors' choices (the
  edge, the symmetry, the tilt, the worm's eye) all came through.
- **It rescues the weak shots.** Leone's extreme close-ups, slabs of
  armour in the engine, read as weathered gun barrels and cockpit glass;
  the low-detail models become machines. The model also adds what the
  look implies (rain and a moon for noir, puddles and mist for Spielberg)
  and turns stubby arms into cannon.
- **Registration is weak on painted styles.** Feature matching found the
  engine frame in the restyle for about half the shots (photographic
  looks best); the rest fall back to a centre crop, which works because
  the model paints the whole frame at its shape and keeps the layout.
  Restyled plates rarely match their frame by features, so the layers
  meet where the model kept both alike: Spielberg's parallax is clean,
  Kubrick's shows faint ghosts where the beams cross the trees. One fit
  stretched the edge of a frame (Spielberg's close-up, a smeared top
  strip). The model may also draw a film border (Kubrick): trimmed.
- **Consistency across shots holds within a chat** (palette, sky, paint),
  but the moon wanders from shot to shot.
- **Smooth moves, captions.** The parallax "jiggled": ffmpeg's zoompan
  snaps each frame's crop to whole pixels, and two layers snapping apart
  show it. `cut_clip.py` now warps each layer itself at sub-pixel
  precision, with the move eased in and out. Captions (each sentence of a
  line while it plays) are an option of the cut, on or off per film.
- **Voices need direction too.** Kokoro put odd stress on "While we do,
  Blucher has to be blind": speaking each sentence on its own with a short
  pause, or rewording, changes the delivery. And a line cut from its
  briefing loses its sense ("blind" means his satellite downlink, said in
  the next line): a staged scene's lines must stand alone.

## Next steps

In order; each is a PR or a commit of its own. The restyle is parked, so
the work is making the engine-frame path a tool and getting it into the
game.

1. **Land what exists.** #202, then #203 (`/simplify` and
   `/code-review high` done and fixed, 2026-12-01). Merge the campaigns
   repo's `staged-art` branch (pushed).
2. **Framing, what is left** (the loop itself works, see stage 2): the
   mask holds every unit and searchlight cone, so a shot of one mech in
   front of another measures both; a plate per unit (each one alone)
   would measure the subject alone. Buildings' sizes from the catalogue
   instead of guesses. The mechs' layer takes a sliver of ground at the
   horizon with it (seen in the testbed's hero shot): trim the mask to
   the unit's own pixels.
3. **The tools in the engine repo:** `scripts/stage_scene.py` (solve,
   write the ABL, build and shoot scene and plate, check, cut list), with
   unit tests for the solver (projection against the calibration numbers)
   and the ABL writer, as `test_build_mission.py` does for missions; the
   board and the scene in one file; calibration once per unit type, kept
   in a table. OpenCV only for the checks and masks (a venv, set up in the
   media skill). The scene and board files may sit with their campaign
   (the testbed's are in `campaigns/testbed/staged/`).
4. **Watch it in game** (stage 7): Thorin's `th_intro` now builds with
   intro3 staged; play the campaign's start on PC and on the Quest. A
   painted still cutting to engine frames is a change of look: the
   campaign's stills may want staging too, or a grade to meet halfway.
5. **The free camera's depth range:** the near plane is 20 m and the far
   plane stays about 61.5 km; no flicker showed under llvmpipe, but on a
   16-bit depth buffer (GLES) distant decals may z-fight. Pull the far
   plane in for a free camera if they do.
6. **Paint player units from the spec.** In single player they wear the
   prefs' colours and ignore `paint`: a builder flag, or a part key the
   engine honours, so a scene needs no prefs editing. Document the
   0xAABBGGRR order in `build_mission.py`'s docstring.
7. **Direction help:** the shot vocabulary and editing rules in the media
   skill, with intro3's board as the example; `check` to flag a cut that
   breaks them (screen side, size change, angle change). Storyboard
   drafting from the lines is a job for `/mc2-campaign-media`.
8. **The engine look, cheaply:** a grade in the cut (contrast, a colour
   cast per scene, grain, a vignette) instead of a restyle; the engine's
   higher detail settings (detail textures, shadows) are already on. The
   engine's sky is a flat band: a painted sky plate behind the plate's
   sky pixels would lift night scenes.
9. **Poses in the board**: a shot's `pose` (parked, standing, walking,
   fallen) and a `sequence` (several frames of one angle, a second apart,
   for a power-up or a fall), cut as a flip-book or stills; firing (an
   attack order on a target) and walking with movement still to try.
10. **Stage the other Thorin beats**: intro3 for real, end1 (Blucher's Atlas
    under a white flag, outside the fort on mc2_21), then any briefing that
    would read better as a scene. People (Christifori) are not in the
    engine: cut to his portrait or a prompted still for those lines.
12. **Direction in the board**: done as a prototype (`grammar.py`, a beat
    sheet and a director to a board). Left: parts as subjects (cockpit,
    gun arm) for close-ups; checks for composition (thirds, edge, lead
    room) and for what stands in front; the beat sheet written by the
    design stage; the director per campaign in `build_media.py`. Then
    sound: silence, a sting, a drone, as stems under the voices.
11. **Restyle, if it comes back:** the stages above stay as they are
    (the cut list); two restyles a shot, the full frame then its plate,
    layered by `plate_layers.py` (tried: clean parallax); a `staged` line
    in `shots.txt` per scene with the prompts used.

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
- **Clean frames:** movie mode with `MC2_FREE_CAMERA` hides unit bars,
  selection brackets and labels (`Appearance::toEye`); before, every player
  mech had brackets and a health bar. Stock cutscenes keep theirs (a
  tutorial may point at a unit that way).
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
