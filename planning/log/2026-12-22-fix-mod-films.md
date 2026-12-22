# 2026-12-22: a mod's films play (`fix/mod-films`)

Phase 4 of `ARCHITECTURE-REFACTORING.md`, the media fix. `MC2Movie` opened
`./data/movies/<name>.mpg` itself, past the mod layers: a film only a mod has
did not play, and a mod's version of a stock film showed the stock one. Seen on
`pi-port` with a mod that carries only `msft.mpg` (strace: only the game
folder's path is tried).

The path now comes from `findFile` (`mclib/file.h`), which answers in one
lookup where `File::open` would read a name: the layer and the path on disk. The separate `.wav` always went through the layers, so with films
layered a stock `.wav` could have played over a mod's film. The rule
(`mclib/film_source.h`, unit tested): a `.wav` from below the film's mod plays
only when the film has no sound of its own. No mod relied on the old behaviour,
as no mod's film played. Without a mod nothing changes.

A film's path is logged when it starts: `MC2_LOG=audio:info`.
