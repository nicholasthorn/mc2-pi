# feat/train-cars-campaign (2026-12-24)

`scripts/build_campaign.py` and `scripts/build_media.py` take `--mod DIR`, as
`build_mission.py` does, so a campaign's missions may name the vehicle types
of a mod's `data/objects/movobj_add.fit` (the train cars of `mods/trains`).
One lookup, `build_mission.all_units`, serves all three. A campaign built
`--as-mod` is refused unless its `dependencies` list the mod: the game would
otherwise start it without the units. Scripts and their tests only; no
engine code. Not run: a real campaign with a train (none exists yet), and
`build_media.py` end to end with `--mod` (its tests cover the unit lookup,
not the ffmpeg run).
