# Scripts and mod data from the Vulkan remaster, batch 11 (2027-01-01)

Branch `fix/remaster-mod-scripts`. Their `main` read at 1d95a99dd3. Faults that a
working mod can meet; what only a damaged file sets off is left out.

**Scripts and the pilot brain**

- callstrike with target -1 strikes the position given, not the unit whose
  script asks (1fe7c50bd7). getobjectmaxdmg gives what an object can take, not
  what it has taken (1f2c3d7373, 027c1c6e70).
- A scripted withdraw is no longer replaced by the unit's old move order
  (1d95a99dd3).
- A whole number is taken where a command wants a real (b268b24828). Strings
  compare by their text (dbb025a550), an empty string can be passed
  (df9c1fbda4), and `//` or `#` inside one is text (7bb0425184).
- `#include_` in an included file starts from that file's folder (89eabe1585).
- createinfantry takes the arguments it reads (ac964bf49a); setdebugwindow
  refuses a window there is not (3e73fd054b); -1, which the stock scripts use,
  still works.
- The alarms for a new unit and for a unit put out of action tell the script who
  caused them (06e1a360ee, 7836946a3e).
- Dividing the smallest whole number by -1 ended the game on x64 (4005728b18).
- Smaller: a state's name asked for in a variable is not changed (6f5063b825); a
  move order is compared by its own points only (34f9fc72e1); a map that is not
  square has the right number of rows (b3dd89edcc); a long log line keeps its
  end (5df0bcb750); a pilot's first radio message starts from a clean record
  (b83664f47a).

**Units**

- Ammunition: a bin with no weapon for it, or more kinds than the game counts,
  no longer stops the game or reads past the table (d9cb1aee8e, 0b3959a15d,
  58f039e2a1, e7ad96de35).
- A location with no armour or no structure in a mod's sheet is not 0/0 in a
  unit's rating (3392ade13f, cf5a2a5b53, d4ff4447cd, fbda35b48f).
- Components a mod's table does not have are refused or passed over
  (f4fabcaf1d, b16689a39d). A called shot at an arm or leg hits a vehicle on one
  of its sides (29798bc65f).
- A gate under which the two movement maps differ sets both right (c93b8fb85b).
- A strike's hit count is held to 32 (583f0d5e40), and a strike whose object type
  a mod lacks does not happen (624d8e47ac).
- Also: a position by compass direction is the right way round (251afa9760);
  missing pilots, roster entries and names (22ec1d5aeb, 1fdc9d7c71, e8226582be,
  e9a54c8cfc, 9c97126e04, 3548ab9d8a, d3701025ce); the combat log names what was
  hit (2520232da0, 4478c6a4d1, 98702c0377).

**Missions**

- A map object of a kind that cannot be placed is left out, with a line in the
  log (edcbca4616, c073d385be). So is a mech that a script adds and the mod has
  no data for (81feaa23da). A pilot file that is missing or bad is named in the
  log, and the pilot has the defaults (b2f73745e0, 8270d0d708, c0ab7c95bf).
- Squad numbers above 127 are kept (ae42c9f6fd).
- A save keeps the general alarm and the scripts' global values (289f0395c1). An
  older save loads as before. The alarm sounds again when it is raised again
  (52a9090788).
- Multiplayer: a unit that starts disabled is the same on every machine
  (b0d6801eb3).
- The salvage list leaves out mechs that were never in the mission (a790370b38).

**Reading a mod's files**

- Numbers of more than nine characters in a list (400404e97b, for all eight kinds
  of list; theirs for one). A cell of blanks in a table is an empty cell
  (91a04a6a5b).
- Counts from a file are held to a limit, well above what any campaign here uses,
  and the log says so (9fe2e0867a, 067fea3bd8). A terrain type the map set does
  not have is drawn as type 0.
- Models: a part without texture or colour faces (3ae3b5a14e), an empty detail
  level or shadow (e680c7d615, 21cef8ee20), a mech without one of the gestures
  (21cef8ee20), more parts than the fixed list (a562bc926c), bounds that are not
  complete (f3d2b4e419).
- An explosion that leads back to its own object does not load for ever
  (edf539a73f).
- A map's own height image uses its whole range for the shadows (d10f4d043b). No
  stock map has one.
- 16-bit TGA images without transparency are solid (e13958c54f; the stock game has
  none).
- Accented letters have their own width (2a15e3f5dd).
- Screens: the multiplayer colours screen without its base or stripe button
  (6aeef170c9), a game type with no name (ff00582f58), cursors and weapon
  effects with cells missing (1449c4a6e8, 1e2d40b0a7, a1a455704a), a map with
  `.fit` inside its name (cbabf3c1a9), free disk space on Linux (b0ae028857).

**Checked against the stock game**

Five battles (mc2_01, mc2_05, mc2_10, mc2_16, mc2_19, 1200 to 1500 frames with
a fixed step and seed) end in the same state as without these changes. The stock
missions do not use the scripts whose commands answer differently now.

**Left**

- 95ff7094b5 and 3c2573d889: how scripts move the camera, another design here.
- fb9e1e8f39: a missing font already stops the game with a message here.
- The relink of ammunition on load (e7ad96de35) and the terrain half of the gate
  fix (c93b8fb85b): damaged saves and converted maps only.
- The unit list half of b268b24828, not looked at.
