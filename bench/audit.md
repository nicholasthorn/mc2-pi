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

## Camera passes

Use these scenarios with the indicated profiles. Stock is included as a
control. The 90-frame settle segment precedes two 300-frame measurements.
Each scored pass has a screenshot at its midpoint.

| Scenario | Profiles | Workload |
| --- | --- | --- |
| bench/audit_terrain.fit | cover-1 cover-2 detail-1 detail-2 reach-1 reach-2 | Low grassland pass and high view of the road through trees |
| bench/audit_shore.fit | shore-1 shore-2 | East bank and shallow water on mc2_01 |
| bench/audit_fog.fit | fog-1 fog-2 sky | Low valley and ridge on mc2_03 |
| bench/mc2_19_heavy.fit | models beams particles trail-1 trail-2 decals-1 decals-2 | Weapons, smoke and impacts |

The daylight town scenario from #341 can be supplied by path if available.

## Timing

For a separate GPU pass add `--gpu-timing` to bench_sweep.py or bench.sh
(`-benchgpu 1` alongside `-bench` directly). Leave it off for history, which
has no equivalent instrumentation. Repeat the same current-build workload
without queries to gauge their overhead. No new switches are needed for the
existing CPU stages.

Desktop GL uses elapsed queries. GLES needs EXT_disjoint_timer_query.
The trace adds gpu_ms (draw_screen, before capture and swap), gpu_world_ms
and gpu_ui_ms. A sequence of non-overlapping queries partitions the draw.
World and UI refer to the existing world_render and ui_render sections.
They do not account for every command. A deferred draw counts where the GPU
executes it. GPU and CPU work can overlap. Do not add their durations.

The query ring checks availability before reading results. Unsupported,
disjoint, over-capacity, implausibly long or missing samples have empty fields. The final
drain runs after the measured loop. Query boundaries may change batching
on tile renderers. Check real hardware before making decisions.

The [AUDIT] line records in-use graphics options, time from engine initialization
to the first gameplay draw (init_ms) and Linux process peak resident memory
(rss_kib). These are whole-run diagnostics. Initialization includes loading
and startup work. The sweep rejects mismatched option values.
