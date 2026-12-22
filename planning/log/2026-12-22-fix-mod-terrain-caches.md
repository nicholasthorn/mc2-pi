# 2026-12-22: a mod's ground tiles show in the transitions (`fix/mod-terrain-caches`)

Phase 4 of `ARCHITECTURE-REFACTORING.md`, generated caches. The terrain's
transitions are painted once from the tiles and then read back. Which tiles they
came from was not recorded. On `pi-port`, `mc2_10` with a mod that repaints the
cement tiles used the stock transitions already in the game folder, so roads and
pads kept their old edges, and another dependency under the same mod changed
nothing either.

A run with mods now keeps its transitions in `mods/<top>/cache/terrain-<number>/`,
where the number stands for the mods' versions of the files they come from
(`mclib/terrain_cache.h`, unit tested). A shipped list is used only when no mod
above it has any of those files, so Omnitech and the stock game load as before.

A transition first needed during a quick load has no source tiles to paint from.
It is still drawn as before, but no longer saved: in a cache folder of its own it
would have started a list that hid the shipped one.

Checked on x64 desktop GL (WSL) with `mc2_10`, one mod over a dependency that
repaints the cement tiles red or blue: red painted 69 transitions of its own, 38
of them different from stock's; a second red run read them back; blue painted its
own; back to red, and then to stock, each read its own and wrote nothing.
`-deterministic`, 300 frames without mods: the same end state as `pi-port`.
Nobody has looked at the ground on a screen.

Still open in phase 4: which name wins when one layer has a stock file name and
another has MC2X's name for it. That is a decision about how mods are written.
