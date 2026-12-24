# feat/trains (2026-12-24)

Trains, for the MechCommander 1 import: a `[Trains]` block in a mission file
names ground vehicles as cars and a polyline as their track, and the engine
moves them along it (`code/train*.h`, `train.cpp`, one hook in
`GroundVehicle::update`); ABL `setTrainSpeed`, `getTrainSpeed`,
`getTrainCarsAlive`; saved and loaded; left out of network games. A mission
without the block runs the code it ran before. Spec and the open decisions
(what a train does to a unit on the track, models):
`planning/future-features/TRAINS.md`. `scripts/build_mission.py` takes a
`[[train]]` table, and `scripts/train_smoke.sh` runs
`campaigns/testbed/tb_train.toml` headless (plain, fixed step twice, save and
load).

Later the same day, on the user's decision (ram, as MC1): a train with
`RamDamage` in its block rams a live mech or vehicle of 20 tons or more that
one of its moving cars touches. The unit is pushed a cell and takes that
damage, the car takes half the unit's tons, and the train stops dead and
starts again. Off unless the mission sets it; `ram_damage` in the builder's
`[[train]]`; the testbed mission now has a tank on the line.

A review of the ram before the merge: a ramming train always has an
acceleration (5 m/s2 when the mission gives none, or it rammed every tick),
`RamDamage` is held to 10000, nothing in the air is rammed, and a unit put
out of action takes no more of the blow. The car models (`feat/train-models`,
PR 401) were folded into this branch and PR 400.
