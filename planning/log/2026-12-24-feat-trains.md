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
