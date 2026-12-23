# Comparing benchmark runs

Run the same workload at least twice per build, with separate output
directories. For example, use the same game data and change the build
and output paths for the second command.

```sh
bash scripts/bench.sh --game-dir ../game --build-dir ../build-a --scenario bench/mc2_19.fit --runs 3 --out ../a
bash scripts/bench.sh --game-dir ../game --build-dir ../build-b --scenario bench/mc2_19.fit --runs 3 --out ../b
python3 scripts/bench_compare.py ../a ../b
```

A directory selects segments.csv if it contains rows, otherwise results.csv.
Pass two CSV paths to choose explicitly. Whole-run results omit the scenario
name, so check that the scenario, FOV and GL/GLES build are what you intended.
The renderer column identifies CPU or GPU, not the graphics API.

Rows match by mission, scenario, segment and renderer. Failed and unmatched
rows are reported and skipped. Keep one commit, label and configuration per
workload in each input. The tool rejects mixed groups or unequal frame counts.
Different recorded settings between builds produce a warning and suppress flags.

Range is maximum minus minimum within each group. Change is the difference
between the two medians divided by A's median (n/a for zero). Flags require
at least two runs each and a difference larger than both ranges. This is a
noise heuristic, not a significance test. More draws or triangles describe
workload changes. Look at frame times to judge their cost.

## Inspecting frame spikes

Choose two successful runs of the same workload from the logs directories.
Supply their frame traces directly. For example, with one CPU run per directory:

```sh
python3 scripts/bench_compare.py ../a/logs/*_cpu_run1.frames.csv ../b/logs/*_cpu_run1.frames.csv --plot timing.svg
```

Open the SVG in a browser. The top panel is A, the bottom is B. Both use the
same square-root scale and keep every frame, including loading spikes. Dashed
lines show segment boundaries. Compare the same frame in each panel, then
check the stage columns in the CSV to see where time went.

Trace files lack the status and settings columns. Verify those in the summaries
first. The plot rejects different lengths or segment sequences and warns if
simulation checksums differ. Plotting uses only the Python standard library.
