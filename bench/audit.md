# Graphics cost audit

Use a separate source checkout per revision. Build each first. The historical
reference for December 12-22 is a86705471 (the last commit before December 12).
Use identical CMake build types and graphics APIs. The historical binary needs
its own shaders, resources and bench.sh. Keep its checkout at the built commit.

From the new checkout, with Linux paths:

```sh
python3 scripts/bench_sweep.py --game-dir ../game --build-dir ../current-gl \
  --baseline-build ../history-gl --scenario bench/mc2_19.fit --runs 5 --out ../night
```

The sweep copies the game data into temporary storage. The input stays intact.
Each repeat runs in a fresh process with a private configuration directory.
Keep the host, graphics driver, resolution, game data, FOV and power settings fixed.
Use a fresh output directory. GPU is the default. Use `--renderer cpu` only for
headless functional checks with Xvfb and llvmpipe. Add `--fov 100` for a wider
flat view. This does not model stereo or headset pacing.

- history uses the old engine and the input options file.
- stock uses the new engine with the configurable additions turned down or off.
  It cannot undo renderer or simulation changes compiled into the engine.
- default sets the current graphics defaults explicitly for GL or GLES.
  Other settings come from the same input file for all trials.

History to stock includes every intervening engine change. History to default
is the total change. Default relative to stock measures the settings together.
Use `--profiles all` for individual experiments, or list profiles from
`--help`. Dependencies are added automatically. Shore levels compare with
ground shading alone, and reach compares with detail level 2. Timing deltas
are not additive. Terrain splatting requires authored map assets and takes
precedence over ordinary detail. Use unsplatted stock maps to measure detail.

The order reverses on alternate repeats. Keep the entire output tree. Each
completed trial has trial.json, options.cfg, results.csv, segments.csv and
logs containing the trace and screenshots. A failed subprocess stops the
sweep and leaves diagnostics without a completion marker.
