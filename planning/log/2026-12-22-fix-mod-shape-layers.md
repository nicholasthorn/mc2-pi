# 2026-12-22: a mod's model is used, whatever its date (`fix/mod-shape-layers`)

Phase 4 of `ARCHITECTURE-REFACTORING.md`, "First change". The shape loader
compared the times of the `.ase` and `.tgl` it found without asking which layer
each came from. A mod's `.ase` older than a loose stock `.tgl` was ignored, and
a mod's `.tgl` older than an `.ase` below it was made again from that `.ase`.
Seen on `pi-port` with four stock mech arms as `.ase` in a mod, dated 2020:
`mc2_01` read the game folder's `.tgl` files, now the mod's `.ase` files.

`derivedNeedsMaking` (`mclib/derived_file.h`, unit tested) asks the layer first
and the time only within one. Animations (`.agl`) follow the same order.

With that rule a `.tgl` saved in the active mod's folder from a dependency's
`.ase` would have been used for ever, also after a change of dependency. It is
saved beside its `.ase` instead (`gos_CachePathBeside`).

Real data: Omnitech has 1801 `.tgl` and 2823 `.agl` and a single `.ase`, all in
one layer, and stock keeps its models in `tgl.fst`, so nothing there changes.
