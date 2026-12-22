# 2026-12-22: the higher mod wins under MC2X's file names too (`fix/mc2x-name-by-layer`)

Last item of phase 4 in `ARCHITECTURE-REFACTORING.md`. MC2X renamed some files
the game opens by name. The game asked for stock's name in every layer before it
tried MC2X's, so a mod's `mc2xcomp.csv` lost to a `compbas.csv` in any mod below
it or in the game folder.

The user decided: the higher layer wins, whichever name it uses. Stock's name
still comes first within one mod and in runs without mods. One test,
`mc2xNameIsHigher`, serves the data files (`stockOrMC2XFileName`) and the
layouts (`FitIniFile::open`). `test_mc2xlayers.cpp` failed before the change.

The AI rule "Magic Enhanced" asks which corebrain the mission will load before it
offers Magic's brains. It now asks by the same rule: with a layer's
`mc2xcore.abx` above the stock library, it ran Magic's warriors on that library
(reproduced with stand-in files, `MC2_MOD_DEPS` and no active mod).

Real mods: Omnitech has no MC2X names. The MC2X mod folder has four of them
loose, and its archives replace the stock ones whole, so it already read its own.
