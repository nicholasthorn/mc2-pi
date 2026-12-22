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
