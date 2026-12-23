# 2026-12-23: remaster fixes, batch 4 (`fix/remaster-batch-4`)

From the Vulkan remaster at `784533d2f`. Escape in a mission's intro no longer
cuts the next mission's short (59ae82098). The points that shots, dust and
smoke use on a vehicle, building or mech are looked up again whenever its
drawn shape changes (64e8d6475, which does a vehicle's hit point only): in the
stock data 24 of 28 vehicle types, 33 of 348 buildings and 29 of 36 mechs
number at least one of them differently between their levels of detail or
wreck. A fitted sensor or ECM is named once in a mech's loadout list
(b05f7cdba). A mission script's `fileopen` makes only small, plainly named
logs in `script-logs` in the user data directory, and a bad file handle is
ignored (69426f9cc, a5cedb0d7). Loading a battle needs no temporary files, so
a full disk cannot lose the running one (fba933efa checks them first instead).

Looked at and left: the rest of the 229 commits since `4d457631b` are for the
remaster's own renderer, lockstep multiplayer and tools.
