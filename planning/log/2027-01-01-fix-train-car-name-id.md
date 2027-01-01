# 2027-01-01 fix/train-car-name-id

A played run of `m1_0401` on the Quest logged "Requested string id: 4294967295 not found" 143,478
times. A vehicle type that names itself with `DisplayName` (the cars of `mods/trains`) kept -1 as
its name id, and an enemy vehicle seen on sensors only, by a sensor specialist of Elite or Ace
rank, has its label loaded by that id every frame. Such a type now gets an id for its words
(`mc2::vehicleNameId`, asked for again when a save is loaded), so the contact label and the label
under the pointer show "Boxcar"; a unit with no name at all is labelled by its weight class, and
`Mover::drawSensorTextHelp` draws nothing for -1. Reproduced headless on desktop GL (9,992 lines
in 900 frames before, 0 after, also through a save and load).
