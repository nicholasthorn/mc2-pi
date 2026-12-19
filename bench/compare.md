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
