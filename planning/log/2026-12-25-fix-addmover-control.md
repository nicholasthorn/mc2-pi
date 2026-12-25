# Units that join the player take orders (2026-12-25)

Branch `fix/addmover-control`, PR #409.

A unit handed to the player by a mission script (`addmovertoplayer`, an Omnitech
ABL command) joined the force bar but never moved. `moveMoverToForce`
(`code/ablmc2_roster.cpp`) gave it `CONTROL_PLAYER`, the 2001 keyboard debug
mode, whose update runs neither the pilot's brain nor the player's orders
(and is empty for vehicles). It now gets `CONTROL_AI`, as every unit a
mission file loads does, the player's own included.
`removemoverfromplayer` goes through the same function and was already right.

Verified: a test mission on mc2_03's map (two enemy units, a Harasser and a
Flea, joined on the first frame and then given a brain that walks to a
point), headless, `-deterministic -autoexit 700`, Linux x64 desktop GL under
llvmpipe. Before, both stand at their start at frame 640; after, the
Harasser is 740 units and the Flea 960 units away. No renderer code changed;
GLES and Windows only built by CI.

Left: a save made in such a mission before this fix keeps the unit's old
control type (it is part of the saved mover), so the unit stays stuck in
that save; restarting the mission clears it.
