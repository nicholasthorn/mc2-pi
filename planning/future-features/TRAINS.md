# Trains

Status: first batch built on `feat/trains` (track logic, mission data, the
train manager, `setTrainSpeed` and two queries, a headless test mission).
Open decisions are in section 8. Wanted by the MechCommander 1 import
(`MC1-IMPORT.md`): two MC1 missions have a moving train, and this engine had
none.

## 1. What MechCommander 1 does

Read from the MechCommander Redux sources (a readable port of the 1998 game;
no licence file, so read for behaviour only, nothing copied) and from the
installed game's data. Not run.

- **A train is a rigid line of cars, not a track follower.** Each frame one
  move vector, from the lead car's fixed heading, is added to every car. The
  heading comes from the lead part's `Rotation` at load and must be one of
  45, -45, 135, -135 (a straight run along a map axis). Railroad overlay
  tiles are never read: there are no curves, no junctions and no end of the
  line. A train left running drives off the map (one mission's own script
  stops it "before it blows up the mission").
- **Mission data.** `[Trains] NumTrains`, then `[Train<n>] NumCars, Car0..`,
  each `Car<i>` a mission part number, the engine first. Only the engine's
  position is used; the cars are placed 84 world units apart behind it.
- **Ids.** Every car has its own part id, `512000 + 100 * train + car`. So
  512000 is the engine of train 0, not the train.
- **Classes.** Engine and cars are one class, a big game object that is not
  a mover: no pilot, no brain, no weapons, one pool of hit points. The train
  itself is a small record (cars, speed, wanted speed, limits) updated before
  the objects.
- **`setTrainSpeed(id, speed)`**: `id` is any car; it sets the wanted speed of
  that car's train, in metres a second, clamped to the train's top speed
  (45). The speed ramps: 5 m/s2 up with an engine, 2 m/s2 down. Negative
  runs it backwards without turning it. Without an engine the cars cannot be
  powered and coast to a stop.
- **Damage.** Each car is a target of its own. Listed hit points are 13 to
  90, but a second rule destroys a car at half damage, or by a per-frame
  roll once it has taken 10, so in practice a car dies at about 6 to 10
  damage. A destroyed car explodes (two car types hurt their neighbours),
  stays as a wreck, and leaves the train.
- **Derailing.** When a moving train loses a car, every car behind it
  derails: stops where it is, turned a random angle. Derailed cars are not
  dead to scripts and still have to be shot. Cars ahead, with the engine,
  carry on. Lose the engine while moving and everything derails. A car on a
  destroyed railroad bridge is wrecked at once.
- **Script tests.** No "train" test exists. `isDead(id)` per car (mission
  0205 checks all eleven ids), `getObjectPosition(512000, ...)` and
  `inHotSpot(512000, x, y, radius)` (centre in world units, radius in
  metres) see the engine alone.
- **Units on the track.** A collision is a radius test per car. Any collider
  of 20 tons or more stops the train dead (it then accelerates again). The
  unit takes a fifth of the train's total tonnage as damage (about 175 to
  210 for these trains: fatal to most things), is turned 90 degrees and
  bounced to the next cell; the car takes half the unit's tonnage. Buildings
  stop a train the same way. Each car also path-locks three cells under it,
  which movers treat as costly and wait for, not as impassable. Rails
  themselves are passable.
- **Art and sound.** Pre-rendered 2D sprites. No running sound (the hook
  was never given a sample).
- **Save and multiplayer.** The 1998 game has no mid-mission save. Its
  editor writes trains for single-player missions only.
- **The two missions.** 0205 "Destroy Supply Train": engine and 10 cars,
  started by the script at 8 m/s at 17 s, lost if the engine passes a line
  on the map, won when all eleven are dead. 0401: engine and 12 cars as
  scenery, set to 16 m/s when the player reaches a spot and to 0 when the
  engine reaches another. Both run on one straight north-south column of
  railroad tiles.

## 2. What this engine had

Nothing: the class name `TRAINCAR` (a `Fatal` in `code/objmgr.cpp`, a dead
case in `code/mech.cpp`), the id range `MIN_TRAIN_PART_ID` in
`code/unitdesg.h`, and train fields in the 2001 network chunks. No ABL
function, no object type, no art.

## 3. Design

**The cars are ordinary ground vehicles; the train only moves them.** A
train is a list of mission parts plus a track, and a small manager that, once
a tick, works out how far along the track each car is. A car's own update
then stands it there, facing along the track, instead of driving.

Why not a new mover class as MC1 has: a ground vehicle already has everything
a car needs here and a new class would have to grow again. It is drawn (any
vehicle model, so the art is a data choice), targeted, damaged and destroyed
with an explosion and a wreck, seen and fogged, saved and loaded, listed in
the state hash, and known to every ABL function by its part id (`isDead`,
`getObjectPosition`, objectives that name a unit). A car may even carry
weapons: an armed train needs no code. The whole feature is then one hook in
`GroundVehicle::update`, and a mission without a `[Trains]` block runs
exactly the code it ran before.

Pieces:

- `code/train_track.h` (no engine types, unit tested): `Track`, a polyline
  with `poseAt(distance)` (position and the mover rotation that faces along
  the leg) and `nearestDistance(point)`; `advance()`, one tick of motion
  (speed to the wanted speed by the acceleration, head by the speed, a dead
  stop at either end of the line); `pulledCars()`, which cars the engine
  still pulls.
- `code/train_fit.h` (unit tested): the `[Trains]` blocks, read from a
  mission file or a save and written to a save.
- `code/train.h`, `train.cpp`: the manager (`mc2::train`). Loads after the
  mission's parts exist, updates before the objects each tick, answers the
  car hook and the script functions.
- `GroundVehicle::update`: a car skips crash avoidance and, where a vehicle
  applies its velocity, takes the track pose instead.

**The track is data.** A polyline in world units in the mission file. The
engine knows nothing of railroad tiles or of MC1; the MC1 converter writes
the line from the map's railroad tiles (for both MC1 missions, two points).
Curves work because the pose comes from the distance along the line: cars
turn at each corner (a polyline has corners, not arcs; a converter that
wants a smooth bend writes more points).

**Mission file.**

```
[Trains]
l NumTrains = 1

[Train0]
l NumCars = 3            the cars are mission parts, the engine first
l Car0 = 12
l Car1 = 13
l Car2 = 14
f Spacing = 60.0         between cars, world units
f Speed = 0.0            metres a second at the start
f Acceleration = 2.0     metres a second squared; 0 or absent: at once
f Start = 120.0          optional: the engine's distance along the track
f RamDamage = 190.0      optional: what a unit the train rams takes; 0 or
                         absent: the train passes through units
l NumPoints = 2          the track, world units
f Point0X = -1000.0
f Point0Y = 500.0
f Point1X = 1000.0
f Point1Y = 500.0
```

`NumTrains` and `Car<i>` are MC1's own keys with the same meaning. Without
`Start` the engine starts at the place on the track nearest its part's
position (so, as in MC1, only the engine needs one), never so far back that
the last car would be off the line. A positive speed runs towards the last
point. Limits: 16 trains, 32 cars, 1024 points. A train the reader cannot
use (a missing key, a part that is not a ground vehicle) is logged and left
out, but keeps its number, so the script's other trains are still the ones
it means.

**Cars, wrecks and the rest of the train.** A car is alive while its vehicle
is neither destroyed nor disabled. The engine pulls the cars ahead of the
first dead one; a dead car stays on the line as a wreck and everything
behind it stops where it stands. With the engine dead nothing moves. The
front part cannot back through the wreck. This is MC1's result (the cars
behind a loss stop and still have to be shot, the front carries on) without
its random derail angles, which would need the cars to leave the track and
would make a save harder to check.

**Scripts.**

| ABL | Does |
|---|---|
| `setTrainSpeed(train, speed)` | the wanted speed, metres a second (integer or real); negative backs up |
| `getTrainSpeed(train)` : real | the speed now, metres a second |
| `getTrainCarsAlive(train)` : integer | cars neither destroyed nor disabled; 0 is the whole train dead |

`train` is the number of the `[Train<n>]` block. Everything else a script
wants it already has, because a car is a unit: `isDead(car)`,
`getObjectPosition(engine, ...)`, the unit-in-area tests, a "destroy unit"
objective per car or one objective the script completes when
`getTrainCarsAlive` reaches 0. The converter maps MC1's id
`512000 + 100 * train + car` to the car's part id, and the first argument of
`SetTrainSpeed` to the train number.

**Save and load.** The save's mission settings (a FIT file inside the save)
get the same `[Trains]` blocks, with the train's speed and each car's
distance and watch id added (a loaded save has its objects back under their
watch ids; `Mission::load` does not read the parts' own). A mission with no train writes nothing, so its saves are
byte for byte what they were, and an older build loading a newer save
ignores the blocks. A save from before this has no blocks and loads as
before. No on-disk struct changes (`ondisksizes.cpp` is untouched).

**Deterministic runs.** The motion is a function of the tick length and the
wanted speed, with no random numbers and no frame-rate input; it runs in the
sim part of the tick, before the objects. The cars are movers, so they are
in `[STATEHASH]` and the state log already.

**Multiplayer: left out.** A `[Trains]` block is ignored in a network game
(logged once). The 2001 chunks have train fields, but nothing sends a
train's position, and the cars' own move chunks describe paths a car does
not have. To be done with the rest of multiplayer movement if a multiplayer
map ever wants a train.

**Units on the track.** Each car marks its cell as occupied as a standing
vehicle does, so path finding routes other units around it. What happens
when a unit and a car do overlap is the mission's choice, per train
(decision 2, taken 2026-12-24: ram as MC1, as a setting that is off unless
the mission asks):

- No `RamDamage` (the default): the engine's ordinary rule, which is
  nothing unless one was ordered to ram the other. The train passes through
  the unit without harm to either.
- `RamDamage` above 0: a pulled car of a train moving at 1 m/s or more that
  touches (extent radius against extent radius) a live mech or vehicle of 20
  tons or more rams it. The unit is pushed to the next open cell and takes
  `RamDamage`, the car takes half the unit's tons, and the train stops dead;
  it picks up speed again by its own acceleration, and rams again if the
  unit is still in the way. The damage is given in parts of 20, each placed
  by the engine's collision hit table, so a heavy blow goes over the whole
  unit and is not spent on one limb. It has no attacker, so the difficulty
  setting does not scale it. One ram a train a tick.
- A ramming train always has an acceleration: MC1's 5 m/s2 when the
  mission gives none, or it would be back at speed the next tick and ram
  every tick. `RamDamage` is held to 10000. A unit put out of action stops
  taking the rest of the blow.
- Passed through either way: wrecks, cars of any train, units under 20
  tons, anything in the air (helicopters, a mech in a jump), and anything while the train is slower than 1 m/s (so a stopped
  train starting again strikes a few times a second at most).

A stand-in car is as fragile as its vehicle type: in the testbed mission a
20 ton hover tank ramming another dies of the 10 damage it takes, which is
MC1's outcome too (its cars die at 6 to 10), so a ram usually costs the
train the car that rammed and everything behind it.

Differences from MC1, kept small on purpose: the damage is the mission's
number, not a fifth of the train's tons; the unit is not turned 90 degrees;
buildings do not stop a train; cars do not path-lock three cells.

## 4. Models

Omnitech has no train art, and MC1's cars are 2D sprites, which a 3D engine
cannot use (and they are not ours to ship).

1. **Existing vehicle models as stand-ins.** Because a car is a vehicle,
   this is only the mission's choice of unit: a heavy tracked hull for the
   engine, cargo trucks or the long transport hulls for cars. Nothing to
   commit, works today, looks like a road convoy on rails.
2. **Existing building shapes** (warehouses, tanks) as cars. They are not
   movers; it would take the new object class this design avoids.
3. **A simple new model of our own**: a boxcar, a flat car, a tanker and an
   engine as low-polygon boxes with a plain texture, made here (Blender or
   generated `.glb`, which the engine loads through the mod model path), so
   they are ours to commit. One to two days including the destroyed state.
   They would ship as new vehicle types in the mod's object table.

Recommended: 1 now (the test mission and the first converted missions), 3
as its own task once the behaviour is agreed. The converter only names a
unit type per MC1 car type, so swapping the models later is a table change.

**Built (2026-12-24, branch `feat/train-models`): the mod `mods/trains`.**
Four vehicle types of our own, made by `scripts/make_train_models.py` from
boxes, prisms and a cylinder with painted flat textures (nothing of MC1,
MC2 or a mod is read), and committed as the script writes them:

| Type (the unit's name) | Number | Armour + structure a side | Tons |
|---|---|---|---|
| `trainengine` | 3900 | 8 + 2 | 80 |
| `trainboxcar` | 3901 | 6 + 2 | 80 |
| `trainflatcar` | 3902 | 5 + 2 | 80 |
| `traintanker` | 3903 | 6 + 2 | 80 |

- **Not `.glb`.** The mod model path (`MOD-MODELS.md`) draws a `.glb` in
  place of a stock building or tree and skips vehicles. A vehicle's shape
  is a 3ds Max ASCII file (`.ase`) named by `data/tgl/<type>.ini`, loose
  files a mod can carry, so the script writes that: the car, its wreck
  (`<type>dam.ase`, the same car crushed, leaning and burnt) and a few
  boxes that cast its shadow (`<type>x.ase`). 66 to 216 triangles a car.
- **Size.** A model's units are world units. A body is 72 long and 16 wide,
  and the couplers reach 42 from the centre, so cars at `Spacing = 84`
  (MC1's) stand coupler to coupler. Closer they overlap; at 90 there is a
  visible gap. Tops are 12 (flat car's deck load 17.6) to 23.6 high.
- **Toughness and weight.** A car dies of 7 to 10 damage on one side (MC1:
  about 6 to 10). All four weigh 80 tons: MC1's ram is a fifth of the cars'
  tons, 175 for its eleven cars and 210 for its thirteen, which is 80 a
  car, so `RamDamage` = 16 a car reproduces it.
- **Numbers.** The types are listed in `data/objects/movobj_add.fit`, a
  table every mod layer may have, read for a number `movobj.fit` does not
  know (`code/movobj.cpp`). `movobj.fit` itself is one file, so a mod's
  would hide Omnitech's: this way the cars sit beside Omnitech's types (to
  2703) or beside none. No stock or Omnitech data file is changed.
- **Using them.** Copy `mods/trains` into the game folder's `mods/` and run
  with `MC2_MOD_DEPS=trains` (or name `trains` in the campaign mod's
  `dependencies`). `scripts/build_mission.py --mod mods/trains` lets a spec
  name the types as units. `scripts/train_smoke.sh` does both for the test
  mission, and with `--stills DIR` saves stills of each car whole and
  wrecked (`campaigns/testbed/tb_train_cars.toml`, `bench/tb_train_cars.fit`).
  Stills from that run: `media/train-cars.jpg`, `media/train-wrecks.jpg`.
- **A car needs a `weapon_01` node** though it has no weapon: without one
  the engine makes its geometry again at every line of sight check, and
  sights the car from the ground. The node sits near the roof.
- **Names:** the string tables have none for a train car, so each type
  gives its name in words, `st DisplayName` in its `[General]` block
  (Locomotive, Boxcar, Flat Car, Tank Car; `code/vehicle_name.h`). Any
  mod's vehicle type may do the same. English only: a table's string wins
  where a type gives a `DescIndex` too.
- **Not done:** an icon of its own, lower levels of
  detail, wheels that turn, rails. Not looked at in a window or on the
  Quest (`HARDWARE-TESTS.md`).
- **Building with them:** `build_mission.py`, `build_campaign.py` and
  `build_media.py` each take `--mod mods/trains`, and a spec may then name
  a car as a unit. A campaign built `--as-mod` must list the mod in its
  `dependencies`, or the build is refused.

## 5. Tests

- Unit (`tests/unit/test_train_track.cpp`, `test_train_fit.cpp`): the
  polyline and pose, the rotation convention, acceleration, both ends of the
  line, the wreck stop, which cars are pulled, when a train rams; reading,
  refusing and round-tripping the blocks.
- Headless (`scripts/train_smoke.sh`): builds the testbed mission with a
  train added (`campaigns/testbed/tb_train.toml`, a `[[train]]` table in
  `scripts/build_mission.py`), runs it with `scripts/smoke.sh`, twice with
  `--deterministic`, and checks the `[TRAIN]` lines: the engine moved along
  the track and stopped at the end of the line, a second train rammed the
  tank standing on its line, and the loaded save brought
  it back. `smoke.sh --play-on 300 --missions tb_train` on the built mission
  also passes: 300 ticks after a load match the same ticks without one.

## 6. Not built

- Smooth curves (arcs between legs), loops, junctions and switches.
- Coupling order other than "ahead of the first wreck": no shunting, no
  cars that roll on by themselves.
- A running sound, smoke or sparks.
- Bridges: a car on a destroyed bridge is not wrecked.
- Buildings in a train's way: it passes through them. The unit a train
  rams is not turned.
- Multiplayer (above).
- `scripts/validate_campaign.py` does not check a `[Trains]` block (the
  engine logs and leaves out a train it cannot use).
- A saved speed keeps six decimals (the FIT writer's), so a train saved
  while it accelerates may differ from an unbroken run in the last bits.
  The 300-tick comparison after a load passes.
- A fuzz target for the block reader: it reads bounded numbers through the
  FIT reader, which has one.

## 7. For the MC1 converter

- Write `[Trains]` as above: MC1's `Car<i>` part numbers carry over (after
  the converter's own part renumbering), `Spacing = 84`, `Acceleration = 5`,
  `RamDamage` = a fifth of the cars' total tons (MC1's rule: about 175 to
  210 for its two trains),
  and two points, from the engine's start along its heading to the end of
  the railroad column (the place MC1's script stops it, or the map edge the
  objective tests).
- Give each car part a vehicle type, a pilot, and a brain that does
  nothing.
- `SetTrainSpeed(512000 + 100*t + c, v)` becomes `setTrainSpeed(t, v)`;
  every other use of a car id becomes that car's part id.

## 8. Decisions for the user

1. **Which models?** Decided 2026-12-24: our own cars (section 4, the mod
   `mods/trains`), judged good enough from the headless stills; a stand-in
   vehicle still works wherever a mission names one. Open: whether the mod
   ships with the game, and a look at the cars in a window or on the
   headset.
2. **What happens to a unit on the track?** Decided 2026-12-24: as MC1,
   the train rams it. Built as a setting on the train (`RamDamage`) that is
   off unless the mission sets it, so the MC1 missions get it and nothing
   else changes.
3. **How tough are the cars?** MC1's cars die at about 6 to 10 damage, a
   few shots. A stand-in vehicle has its own armour, often far more.
   Recommendation: the converter picks light vehicle types (or our own
   models get MC1-like low armour); no engine rule. Our own cars have it:
   7 to 10 damage on a side.
4. **Must the cars behind a wreck still be shot?** As built, and as in MC1,
   they stop but stay alive, and "destroy the train" means every car.
   Recommendation: keep.
5. **May the player's own side have a train?** Nothing prevents a part on
   the player's team from being a car; it ignores move orders. Recommendation:
   allow, untested until a mission wants it.
