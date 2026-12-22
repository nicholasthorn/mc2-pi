# 2026-12-22: terrain transitions follow every tile they are painted from (`fix/terrain-cache-inputs`)

Phase 4's follow-up in `ARCHITECTURE-REFACTORING.md`, the terrain cache. The
cache folder's number stood for the mods' tiles only, by size and date.
Reproduced with `mc2_10` and a mod that repaints the cement (x64 desktop GL):

- A stock overlay changed under the unchanged mod: the old transitions were
  used, where a clean rebuild painted others.
- A mod's tile replaced by one of the same size and date (as from an archive
  that dates every file alike): the same.

The number now stands for the game folder's tiles and `textures.fst` too, and
for each file's change time as the disk records it (`gos_FileStamp`), which a
copied date does not hide. Existing cache folders are painted once more.

The contents are not hashed: Omnitech's tiles are 168 MB in 755 files, 1.4 to
3.4 s per load on a busy PC against 77 ms to list them with their dates.

Unchanged: runs without mods, and a transition list the game or a mod ships,
which is trusted as before.
