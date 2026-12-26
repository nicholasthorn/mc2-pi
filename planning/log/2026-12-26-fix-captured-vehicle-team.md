# A captured enemy vehicle joins its captor's team (2026-12-26)

Branch `fix/captured-vehicle-team`.

Capturing a ground vehicle that was on a team stopped the game a moment
later: `SensorSystem.getTeamContacts: null master`. Seen on the Quest in a
converted MechCommander mission (`m1_0302`), on capturing the enemy's mobile
HQ. The capture order (`code/tacordr.cpp`, two places) called
`setTeamId(team, false)`, and for a mover `false` takes it off its old team
(sensor network, roster, the pilot's team) and puts it on no new one. Its
sensor then had no master and its pilot no team, and the next `getContacts`
from its brain asserted.

`captureVehicle` now passes `true` when the vehicle had a team: its sensor
joins the captor's team's network and its pilot that team. A vehicle of no
team is captured as shipped (it was on no sensor network before either).
Neither joins a roster or changes commander, as before: a captured vehicle
is still not the player's to order.

What this changes in play: a captured enemy vehicle's sensor now feeds its
captor's contacts, and its pilot, now on the home team, no longer runs the
enemy's goal planning.

Data swept: stock has 13 `CaptureSpecificUnit` and 12
`CaptureOrDestroySpecificEnemyUnit` objectives (mc2_03, 05, 09, 11, 12, 23,
tut_03, tut_04), Omnitech 10 and 9. Stock's brains never call the script
`getContacts` (only the older orders library does, which Omnitech and the
converted missions use), which is why stock did not stop. None of those
missions was played through a capture here.

Verified: a test mission on mc2_01's map (a Bushwacker with the autoplay
brain captures an enemy CargoTruck whose guard brain calls `getContacts`
each run), headless, Linux x64 desktop GL under llvmpipe. Before: STOP two
seconds in, right after the capture. After: the mission is won and runs on.
`scripts/check.sh` on the desktop GL build passes. No renderer code changed;
GLES and Windows only built by CI. Not run: the headset, and `m1_0302`
itself with the fix (its capture cannot be scripted headless).

Left: the capture is not sent to the other players of a network game
(buildings have a chunk for it, vehicles none), as before.
