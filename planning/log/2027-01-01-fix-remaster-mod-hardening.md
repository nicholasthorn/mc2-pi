# Broken-mod fixes from the Vulkan remaster, batch 7 (2027-01-01)

Branch `fix/remaster-mod-hardening`. Their `main` read at `8f8195664` (0.2.1).
Mistakes in a mod's data or scripts that crashed the game or wrote past a
table. Stock play is meant to stay as it was.

**Scripts**

- Orders and questions about "the current pilot" or "the current unit" from a
  script that has none (a mission script) fail or answer 0 instead of reading
  through NULL (798a865516, 30fa9d206e, ef7f2f4e58, e0c6ffa10a, c5ae043845,
  1f464baf5c). Ours adds `requesthelp`, the commands that took a selected
  building to have a pilot, and `selectwarrior` with a number past the list.
- `trans` to a state that was never written, or `transback` with no state
  before, stays in the state and is logged once (a06868d686). The first
  crashed, the second ended the game. `setstate` goes the same way, so a bad
  handle no longer reads past the states.
- Numbers with an exponent (`2.5e3`) compile (0d36d681c8).

**Orders**

- An order whose target is gone is packed as no order (79ba76ee3d,
  6d6a1fd522): changing the attack range at that moment crashed. A capture
  order whose target is gone is over (0800fe3c94).
- `setChallenger` takes no challenger (8adbe5ec15).

**Units**

- A mech with no gyro skips the gyro checks (9c50614036, d76f110504); ours
  ended the game at its first piloting check. The same for life support (heat
  injuries) and for the sensor when a save is loaded.
- A jump to where the mech stands goes straight up, not to a position that is
  not a number; `terrainAngle` off the map takes no normal (8adbe5ec15).
- A turret's list of shots for the other players is its own 32 long, not a
  mover's 128 (2d17c3cb70). Theirs ends the game when it is full; ours leaves
  the shot out.

**Maps and missions**

- An object placed past the block table goes in the nearest block, and one log
  line says how many there were (9fef73e786, `code/objectblock.h`). Theirs
  moves every object off the map; ours keeps the block of one just off a side,
  as the order of the objects, and so old saves, depend on it.
- Commander groups stop at 16, and a mate past `NumParts` is skipped
  (dd2ddd679d).
- Burning in shadows stays inside the map's edge (a347b031f3) and needs no
  camera (a3cef81dc1).

**Other**

- A component id outside 0 to 254 no longer reads past the shop's table
  (99422a20d0), nor does a variant's.
- The command line stops at 30 words and says so (4325a20634).

**Left**

- Already done here: 2540e33304 (colour maps), 6ab50b3650 (anti-missile
  systems), 07352645f4 (pilots), 9bdf6f9e9f (terrain masks).
- Not taken: 723f42053e's change of what an order to move to a missing object
  answers, as stock scripts see it.
- The model reader (ASE), its own branch with a fuzz target: ce30a587c0,
  ed46b864ec, 13c32c6ecd, 14d9b4712a, ad42774bdb, 1a59ac0e77, 9c9bb8bc12,
  de520f0a93, 733de2ba0c, 50a597fa4f, 826153917d, 2445865af7, 2cd5f3a4a5,
  4060631040, 82721a5021, 84a4171368.
