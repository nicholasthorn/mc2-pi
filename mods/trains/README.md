# Train cars

An engine, a boxcar, a flat car and a tanker for a mission's trains
(`planning/future-features/TRAINS.md`, section 4): vehicle types
`trainengine`, `trainboxcar`, `trainflatcar` and `traintanker`, numbers 3900
to 3903.

Every file here but this one is written by `scripts/make_train_models.py`;
change the script and run it, not the files (`--check` says whether they
match, and `scripts/tests/test_make_train_models.py` runs that). The models
and textures are made by that script alone, so they are ours.

To use: copy this folder into the game folder's `mods/` and start the game
with `MC2_MOD_DEPS=trains`, or list `trains` in a campaign mod's
`dependencies`. Cars 84 world units apart stand coupler to coupler.
