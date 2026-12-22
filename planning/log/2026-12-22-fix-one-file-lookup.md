# 2026-12-22: every file lookup answers for the file that opens (`fix/one-file-lookup`)

Phase 4's follow-up in `ARCHITECTURE-REFACTORING.md`, lookups. `fileExists`,
`findFile` and `File::open` disagreed in two cases, now a unit test
(`test_file_lookup.cpp`) that failed before the change:

- Where the file system tells capitals apart (Linux), `fileExists` said yes to a
  loose file with capitals in its name when asked by that spelling.
  `File::open` lowers the name, so it found nothing, or an archive's copy.
- `fileExists` said yes to a folder, and on Linux `File::open` opened one,
  hiding an archive's file of that name.

`findFile` now makes the one lookup and gives location, path and rank;
`fileExists` and `fileRank` pass on its answer. A save keeps the spelling the
player typed, so the save dialogs ask for it as it is written
(`Spelling::AsWritten`, the counterpart of `File::open`'s `doNotLower`).

Agreed already: backslashes, `./` and `//`, disk-only queries, a loose file over
an archive's, and the order of mod layers. MC2X's file names are not part of a
lookup by path: a caller asks for them (`mc2xart.h`), and no caller of
`fileExists` asks for a stock layout that only has MC2X's name.
