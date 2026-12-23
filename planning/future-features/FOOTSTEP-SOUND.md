# Footstep sounds: hearing how big a mech is

Status: step 1 built (2026-12-23, `feat/footstep-sound`), not yet heard by
anyone; the user judges it by ear before step 2. Where the code
contradicted the first version of this spec, the text below is corrected, and
"Changed while building step 1" lists how. The user asked for footsteps that
scale with the mech's weight and the camera's distance, and perhaps vary with
the terrain. A companion to `GROUND-DETAIL.md` (making the mechs read as big
machines); its layer (c), deeper footprints, uses the same foot-down moment.

## Problem

Mechs walk in silence. A 100 ton mech putting its foot down is one of the
strongest size cues there is, above all in VR, and the game plays nothing.

## What the code and data do today

Read on `pi-port` at `6fe3d6084`.

- **The moment is known.** Each mech's `.ini` gives the animation frames where
  a foot lands (`RightFootDown0/1`, `LeftFootDown0/1` per gesture; 29 stock
  files have them). `Mech3DAppearance::updateGeometry` (`mclib/mech3d.cpp`,
  around line 3135) uses them for the dust puff and the footprint, with
  `rightFootDone0` and its three siblings so that each landing counts once.
  That block runs only for a visible mech, with `sensorLevel > 4` and
  `useNonWeaponEffects` on.
- **The sounds are there, unused.** `FOOTFALL_SMALL` (13, "Mech Footstep") and
  `MECH_FALL_SOUND` (29) are defined in `mclib/sounds.h` and nothing plays
  them. In `sound.pak`:

  | Slot | Recording | Length | Character |
  |---|---|---|---|
  | 13 | `sfx_footfalllrg_soft1.wav` | 0.47 s | a step (volume 0.4 in `sound.snd`) |
  | 29 | `sfx_mech_footfall.big.wav` | 2.58 s | a heavy step with a long tail |

  Both slots hold these recordings in every bank checked: stock, Omnitech
  and MC2X copies, and one built by our own data tools (same data, compressed
  packets). So no new sound files are needed to start.
  A third recording, `sfx_mech_footfall_small.wav` (0.25 s, quiet), is in
  `mc2srcdata` but in no `sound.pak`, so installed games do not have it.
- **Distance is measured from the wrong place for this.**
  `SoundSystem::playDigitalSample` (`mclib/soundsys.cpp`) falls off linearly to
  `FALLOFF_DISTANCE` (1500 world units, about 300 m) from `eye->getPosition()`:
  the ground point the camera looks at. Zooming out makes nothing quieter.
  The camera itself is `getCameraOrigin()` (`physicalPos`).
- **Channels are few.** `playDigitalSample` takes the first free one of
  channels 1 to 12 (some shared with ambient sounds) and drops the sound if
  none is free. There is no priority: `sound.snd` has the field, the code
  does not use it.
- **No pitch.** `gosAudio_Frequency` is a `PAUSE` in
  `GameOS/gameos/gameos_sound.cpp`. SDL3_mixer has
  `MIX_SetTrackFrequencyRatio` (since 3.0.0), so it is now a small addition.
  (`SOUND-POSITIONAL.md` says the mixer cannot; that was SDL2.)

## Changed while building step 1

- **Who is heard.** `sensorLevel > 4` is true for the player's own mechs only
  (level 5). An enemy in plain view has level 0 and is drawn solid, contacts
  have levels 1 to 4, and one lost from sight fades out. The dust test
  would have silenced every enemy. The mech itself knows whether it is in
  plain sight, and gives a weight of 0, which is silent, when it is not.
- **Channels.** The mixer has 32 channels and the game uses 19. Footsteps have
  eight of their own (19 to 26), so they never cost a weapon its sound, and
  the rule about three free effect channels is not needed.
- **The camera in VR.** `getCameraOrigin()` never follows the headset. At full
  size the head is within metres of it; on the tabletop it is far above the
  map, and every step would be silent. `Camera::getEarPosition()` uses the head.
- **The bank's volume** (0.4 for slot 13, 1.0 for slot 29) is left out: the two
  recordings are about as loud as each other, so the table's volumes are used
  as they are.
- **Near is 500 units, not 0.** Falling off from 0, a 55 ton mech 900 units from
  a low camera played at 5%, and light ones were lost even zoomed right in.
- **When full**, voices are compared by how loud they are now, halving every
  0.4 s, so that the long tail of a heavy step gives way to a new one.
- **The weight** is passed each tick with the other values the mech gives its
  appearance. It is 0 until then: so the mech bay and the
  front end need no test of their own.
- **`Terrain::getTerrainType`** is declared and defined nowhere. The ground comes
  from the mission map, which also knows roads and water.

## Scope

In: mechs walking, running, limping and backing up; weight, camera distance,
zoom, terrain; an option; desktop, Quest and Pi.

Out: vehicle engine and track noise, infantry, doppler, HRTF, any change to
how other sounds are played. Nothing about how the game plays changes: the AI
does not hear footsteps.

## Design

### The pure part: `mclib/footstep_sound.h/.cpp`

No GL, SDL, sound system or game state, so it is unit tested. From a footfall
it works out whether to play, and which slot, volume and pitch:

```
struct Footfall { float tons; bool running; Ground ground; float cameraDistance; uint32_t seed; };
struct Voice    { int slot; float volume; float pitch; };
std::optional<Voice> voiceFor (const Footfall&);
```

Starting values, to be tuned by ear, in one table:

| Class | Tons | Slot | Pitch | Volume | Reach (world units) |
|---|---|---|---|---|---|
| Light | up to 35 | 13 | 1.35 to 1.15 | 0.35 | 900 |
| Medium | 40 to 55 | 13 | 1.10 to 1.00 | 0.55 | 1300 |
| Heavy | 60 to 75 | 13 | 0.95 to 0.85 | 0.75 | 1800 |
| Assault | 80 and up | 29 | 1.05 to 0.90 | 1.00 | 2500 |

- Continuous within a class, by weight, so a 70 ton mech is not a copy of a
  60 ton one. Above 100 tons (mods) clamp to the last value.
- As loud as it gets within 500 units (the stock camera comes no lower than
  560), then volume falls to zero at the class's reach. Use a curve that drops quickly at
  first and then slowly, not the linear one: near steps should stand out.
- Running: about 15% louder. The faster rhythm comes from the animation.
- Slot 29 is 2.6 s long. A running assault mech would overlap itself several
  times: a new step of the same mech replaces that mech's last one, with a
  short fade so it does not click.
- Variation: up to 4% pitch and 10% volume, from a hash of the mover's id and a
  step count. **Never `gos_rand` or `RandomNumber`**: both feed the
  deterministic runs and multiplayer (see `mclib/impact_decals.h`).

### Distance

From the camera itself (`Camera::getEarPosition()`), for footsteps only. Weapons and
the rest keep the stock rule: changing them would change the mix of the whole
game, a separate decision. The stock camera is 560 to about 1600 units up, so
the reaches above mean: zoomed right in, everything nearby is heard; zoomed
right out, only heavy and assault mechs, faintly.

Pan stays as `playDigitalSample` does it.

**VR.** From the head, in the world. On the tabletop at the default scale
(1:600, so 3000 world units to a real metre), a head where the table is first
placed is about 2300 units from its middle: assault mechs only, and barely. Heavy
ones come in at about 0.6 m and light ones at 0.3 m; zooming in on the table
brings all of them nearer. Judge by ear. If the table is too quiet, scale the
reach by the table's scale, but keep it quiet.

### How many at once

At most 4 footstep voices, on channels nothing else uses, so steps never cost a
weapon its sound. When full, a new step replaces the
quietest playing one if it is louder, otherwise it is not played. The choice is
a pure function over the current voices, tested.

A lance walking in step makes a machine-gun effect: landings within 60 ms of
each other share one voice, the loudest.

### Who is heard

Only a mech the player can see: on screen, and either one of the player's own or
any other fully in view (`BattleMech::update`). Dust and footprints keep their own
test. Anything else tells the player where hidden enemies are. A step
off-screen is therefore silent too, in the first version.

`useNonWeaponEffects` turns the dust off and should not turn the sound off:
split the test, so that a low-graphics player (the Pi) still hears steps.

### Where it hooks in

`updateGeometry` reports a landing (which foot, where) at the four places that
start the dust puff. The four near-copies become one helper first, as its own
commit with no change in behaviour.

The appearance does not know the mech's weight; the game object does
(`getTonnage()`), and passes it with `setFootsteps`, so `mclib` stays free of
game calls.

It must sound once per step whatever the frame rate: check it with the 30 Hz
tick, drawing between ticks and VR's draw replay (`SIM-TICK.md`), at 0.25x and
4x game speed, while paused, and after loading a save. No steps from the mech
bay, the front end or `InEditor`.

At 4x speed the steps come four times as often: halve the voices or mute; decide
by ear.

### Terrain (step 2)

The mission map gives the ground (`groundAt` in `mclib/footsteps.cpp`, built
in step 1 and only logged so far). Groups, as
`mclib/ground_scatter.h` already maps most of them:

| Ground | Types | First version (same recording) |
|---|---|---|
| Soft | grass, moss, forest floor, tundra, mud | volume x0.8, pitch x0.93 |
| Hard | dirt, ash | as recorded |
| Rock | mountain, cliff | volume x1.1, pitch x1.05 |
| Paved | concrete, cement | volume x1.15, pitch x1.08 |
| Water | the foot is below the water level | volume x0.7, pitch x0.9; needs a splash |

`ground_scatter.h` puts concrete and water together under `None`, so paved
and water need telling apart here. Roads and bridges are overlays or
objects, not terrain types: check `getOverlay` too.

Pitch and volume alone cannot make a splash or a gravel crunch. If the first
version is worth more, step 3 mixes in a second, quiet layer (splash, crunch,
metal ring). New recordings must be ours to ship (made, or CC0), and go in as
separate files, not into `sound.pak`: a mod's own bank replaces that file.

### Option

`FootstepSound`: Off, Quiet, Normal (default), in the options table
(`GameOS/gameos/render_options.cpp`), shown in MORE OPTIONS under a
Sound heading if there is room for one. It multiplies the SFX volume; the stock
SFX slider still governs everything. The remaster has no such option, so the
name is ours: list it in `SETTINGS-COMPAT.md`.

### Styles on trial

First listen (Quest 3, 2026-12-23): "good for a start but then just gets really
annoying"; "works ok in tabletop when you zoom in which gives a good sense of
perspective". Two recordings, every step, all battle. So the option has four
more settings to compare by ear; the one chosen becomes Normal and the rest go:

| Setting | A step is heard |
|---|---|
| Close-up | in full within 600 units of the camera, fading to nothing at 1000 (a mission starts it about 1200 up) |
| Wears off | in full for a mech's first 6 steps, then each at 0.8 of the last, down to 0.12; again in full after 2 s without a step, or when the camera comes within 750 units (once it has been beyond 950) |
| Close-up + wears off | both |
| Heavies only | from 60 tons up |

They change only the volume a step has before the voices are shared out; Off,
Quiet and Normal sound as they did.

## Steps

1. **Pitch in GameOS**, the pure part with tests, the hook, weight, distance,
   voice limit and the option. Terrain is passed through but has no effect.
2. **Terrain** by pitch and volume.
3. **Only if step 2 is worth it:** layered recordings for splash, gravel and
   concrete.
4. **Optional, VR:** a light controller rumble for an assault mech stepping
   close by. No camera shake in VR: it causes sickness.

Each is a PR of its own. The user judges by ear after step 1, before step 2.

## Affected areas

Platform (the pitch slider), engine (`mclib`), one line in game code for the
weight, unit tests. Renderer, shaders, data tools and saves: untouched.

## Verification

- **Unit tests:** heavier is never quieter, higher pitched or shorter reaching;
  silent at and beyond the reach; the voice limit and replacement; landings close
  together; the same seed gives the same voice; odd weights (0, over 100).
- **No change in play:** `[STATEHASH]` the same with the option Off and Normal on
  `mc2_01` and `mc2_19`. Sound is off in `-deterministic` runs, so the
  decision code must run before the sound check for this to prove anything.
- **Counting:** a log category prints each step's mech, tons, distance,
  slot, volume and pitch. One mech walking a known distance gives the same count
  at 30 fps, at 144 fps and in the VR path.
- **By ear (a person):** desktop speakers and the Quest: one light and one assault
  mech; a full company running; zoom in and out; a battle, where no weapon goes
  missing; the tabletop view. Add these to `planning/HARDWARE-TESTS.md`.
- **Mods:** Omnitech and MC2X: the slots still hold footsteps; a bank without
  them stays silent, with no error.

## Alternatives rejected

- **New recordings first.** The two we have cover the range with pitch, and
  ship with every install.
- **Using camera distance for every sound.** Better in principle, but it changes
  the whole game's mix.
- **Playing it from the game's movement code.** It knows the speed but not when
  a foot lands, so sound and picture would drift apart.

## Open questions

- Should enemy steps be heard when the enemy is only a sensor contact? The spec
  says no.
- Does the tabletop view want footsteps at all? Judge in the headset.
