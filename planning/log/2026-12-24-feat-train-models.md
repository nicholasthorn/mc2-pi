# feat/train-models (2026-12-24)

Train cars of our own (PR 401), on `feat/trains` (PR 400): the mod `mods/trains` adds
four vehicle types (`trainengine`, `trainboxcar`, `trainflatcar`,
`traintanker`, numbers 3900 to 3903), each with a model, a wreck and a shadow
shape, all made by `scripts/make_train_models.py` from boxes and a cylinder
with painted textures and committed as the script writes them. Cars 84 world
units apart stand coupler to coupler; a car dies of 7 to 10 damage and weighs
80 tons. Detail: `planning/future-features/TRAINS.md`, section 4.

The mod model path draws `.glb` only for buildings and trees, so the models
are `.ase`, the stock vehicle format, as loose files. One engine change: a
mod's `data/objects/movobj_add.fit` adds object types beside whatever
`movobj.fit` the game or another mod has (`code/movobj.cpp`), because a
second `movobj.fit` would hide Omnitech's. A game without that file looks
nothing new up.

`scripts/build_mission.py --mod DIR` lets a spec name such types;
`campaigns/testbed/tb_train.toml` now runs the four cars, and
`scripts/train_smoke.sh --stills DIR` saves stills of each car whole and
wrecked (`tb_train_cars.toml`, `bench/tb_train_cars.fit`); two sheets of them are
`media/train-cars.jpg` and `media/train-wrecks.jpg`. `.gitignore` lets the
mod's `data` folder and textures in, which its `data` and `*.tga` rules kept
out.

Verified: Linux x64 desktop GL under llvmpipe in WSL: `train_smoke.sh` (plain,
fixed step twice, save and load) and the stills run. Not run: GLES, Windows,
the Quest, a window (`planning/HARDWARE-TESTS.md`).
