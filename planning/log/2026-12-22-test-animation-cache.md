# 2026-12-22: an animation made for one model is never read for another (`test/animation-cache`)

Phase 4's follow-up in `ARCHITECTURE-REFACTORING.md`, animation conversion. The
worry: an animation's binary (`.agl`) is made from its `.ase` and from the model
it is loaded for, so one made for a mod's model could be read for the game's.
**Not reproduced**, so nothing but a test changes (`test_slice_animation.cpp`,
the loader and its writer cut from `msl.cpp`). It loads, cold and warm:

- a mod's model with the game's animation, which writes the mod's version over
  the `.agl` in the game folder;
- the game's model with a mod's animation;
- two models in turn on one animation;
- then without the mod: the game's model moves as at first, and its `.agl` has
  the same bytes again.

Why it holds: the `.agl` is written beside its `.ase`, and read only from a
higher layer than the `.ase`. So a binary the game wrote is never read while its
source is there; the price is that such an animation is converted at every load.
An `.ase` in an archive is not converted at all (`gos_FileExists` looks on disk
only).

What is left: delete an `.ase` by hand after a run, and the `.agl` beside it is
read from then on, made for whichever model came last. Omnitech ships 1 `.ase`
against 2823 `.agl`, so the conversion at every load costs it one file. An
`.agl` that a mod ships is read as it is, for every model that uses it.
