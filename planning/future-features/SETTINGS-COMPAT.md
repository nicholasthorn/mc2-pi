# Settings: our `options.cfg` keys and the Vulkan remaster's

Status: checked 2026-12-13 (step 7 of `REMASTER-ALIGNMENT.md`, section A).
Nothing to rename: every setting the two games share already has the same key.
A read of `code/prefs.cpp` and `code/mechcmd2.cpp` on `pi-port` (`a8670547`),
stock (`305ad87`) and the remaster at `c5bc87466`
(`Gates/preferences_cfg.h`, `Gates/render_options.h`, `code/game_rules.h`,
`code/prefs_io.cpp`).

## `options.cfg`, block `[MechCommander2]`

Both games kept stock's key names, types and the `PlayerName<n>`,
`UnitName<n>`, `IPAddress<n>` keys (both still read stock's single
`PlayerName` / `UnitName` when `PlayerName0` is missing). Shared, same name,
same meaning:

`DigitalMasterVolume`, `MusicVolume`, `RadioVolume`, `SFXVolume`,
`BettyVolume`, `Shadows`, `DetailTexture`, `HighObjectDetail`, `Difficulty`,
`UnlimitedAmmo`, `Rasterizer`, `ResolutionX`, `ResolutionY`, `FullScreen`,
`Brightness`, `useLeftRightMouseProfile`, `BaseColor`, `Highlightcolor`,
`faction`, `InsigniaFile`, `PilotVideos`, `UseLocalShadows`,
`UseNonWeaponEffects`, `AsyncMouse`, `FogPos`, `BitDepth`, `SaveTranscripts`,
`Tutorials`, `PlayerName<n>`, `UnitName<n>`, `IPAddress<n>`.

`ResolutionX` / `ResolutionY` replace stock's single `Resolution` in both
games, under the same names.

Ours only, no counterpart in theirs (kept):

| Key | What |
|---|---|
| `DisplayNumber` | the monitor a full-screen game opens on |
| `FootstepSound` | the sound of mechs' feet: 0 off, 1 quiet, 2 normal (the default); on trial: 3 close-up, 4 wears off, 5 both, 6 heavies only |
| `VRTabletop` | the VR table-top view on the Quest |

Taken from theirs, with the MORE OPTIONS window (`OPTIONS-AND-PICKER.md`):

| Key | What | Default here | Theirs |
|---|---|---|---|
| `VSync` | 0 off, else on (their 2, "fast", is on here and is kept) | 1 | 2 |
| `ScrollSpeedMult` | times the mission camera's scroll speed, 0.5 to 3 | 1 | 2 |
| `ZoomSpeedMult` | times its zoom speed, 0.5 to 3 | 1 | 2 |
| `StartOnBoot` | the campaign the next start menu starts, once: written by the picker before a restart, then removed | not there | not there |

Theirs only, for features we do not have: `UseUpscaledVideos`,
`CareerPreview`, `GeneratedDefinitions`,
`ModDeps`, every render option in `Gates/render_options.h` (`FrameRateLimit`,
`BackgroundMode`, `ShadowQuality`, `SpatialAA`, ... 70 keys) and
the game rules as `GameRules<Key>`. They are for when the feature comes over;
each should then keep their key.

## Game rules

The remaster's `code/game_rules.h` (heat, ammo explosions, called shots,
salvage, drop limit, AI, ...) is a campaign rule set we do not have; its
values live in their campaign save (`[GameRules]`) and as `GameRules<Key>` in
`options.cfg`. Our only rule-like settings are stock's `Difficulty` and
`UnlimitedAmmo`, which theirs keeps as player preferences under the same
names. Our multiplayer rules (`netrules.*`) are the stock maps' game modes and
`TimeLimit`, read from the map files, not settings. Nothing to rename; the
rules come with item 14 (their pure-logic headers) and item 16 (the dialog).

## Same setting, not yet the same place

- **Vertical sync.** Both read the `options.cfg` key `VSync` (above). Ours
  also has the environment switch `MC2_VSYNC=0`, which forces it off whatever
  the key says; theirs has the same switch.
- **Environment switches.** Of our `MC2_*` switches, only `MC2_VSYNC` and
  `MC2_SHADER_HOT_RELOAD` are in their gate table (`Gates/gate_table.json`,
  501 names), with the same meaning. The rest are ours alone (VR and XR,
  AR, touch, network test, smoke and bench). Matching their typed gate table
  is item 11.

## One difference in how the file is written

Ours writes `options.cfg` whole (`CPrefs::save`), so a key it does not know
is dropped on save; theirs rewrites only the lines that changed and keeps
every other line. Settings files are per game folder, so this only matters if
a player copies their `options.cfg` between the two games; then ours keeps
every shared key and drops theirs. Not changed here.
