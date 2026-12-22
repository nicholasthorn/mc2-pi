# 2026-12-22: terrain transitions follow every tile they are painted from (`fix/terrain-cache-inputs`)

Phase 4's follow-up in `ARCHITECTURE-REFACTORING.md`, the terrain cache. The
cache folder's number stood for the mods' tiles only, by size and date.
Reproduced with `mc2_10` and a mod that repaints the cement (x64 desktop GL):

- A stock overlay changed under the unchanged mod: the old transitions were
  used, where a clean rebuild painted others.
- A mod's tile replaced by one of the same size and date (as from an archive
  that dates every file alike): the same.
- A mod whose only tiles are in its own `textures.fst`: on Linux and Android it
  counted as having none, so the game's own transitions were used (found in
  review, a failing unit test).

The number now stands for the game folder's tiles and `textures.fst` too, and
for each file's change time as the disk records it (`gos_FileStamp`), which a
copied date does not hide. Existing cache folders are painted once more.

The contents are not hashed: Omnitech's tiles are 168 MB in 755 files, 1.4 to
3.4 s per load on a busy PC against 77 ms to list them with their dates. A
whole warm start of `mc2_10`, three runs each: 4.8, 5.4 and 3.8 s before, 5.8,
5.5 and 3.5 s after, which is the machine's noise. Not timed on the Quest (`HARDWARE-TESTS.md`).

Unchanged: runs without mods, and a transition list the game or a mod ships,
which is trusted as before, even if a tile has changed since. Not done: the
painting code has no version in the number, and old cache folders stay until
`mods/<id>/cache/` is deleted.
