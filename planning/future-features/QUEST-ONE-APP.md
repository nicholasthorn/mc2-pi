# One Quest app for stock MC2, Omnitech and MC2X

Status: specced 2026-12-13, being built on `claude/quest-one-app`. Builds on
the mod folders of `MOD-FORMAT.md` (PR #213).

## Problem

The Quest has three copies of the same app, each repackaged by hand with its
own data folder: `com.nicholasthorn.mc2` (stock), `com.nicholasthorn.mc2.mco`
(Omnitech) and `com.nicholasthorn.mc2.mc2x` (MC2X). Every engine fix has to be
installed three times, each copy carries its own 700 MB to 1.4 GB of data,
and the `.mco` and `.mc2x` packages are made by hand after `build.sh`
(memory: renamed manifest, `aapt2 --rename-manifest-package`). Mod folders
(`mods/<id>/`, `-mod <id>`) already let one game folder play all three on a
desktop. What is missing for the headset: a way to choose the game without a
keyboard or `mc2args.txt`, saves that stay apart, MC2X as a mod, and a way to
move the two old apps' saves across.

## Decisions (the user, 2026-12-13)

- **Saves: a folder per mod.** Stock keeps `.mechcommander2/savegame/`; a
  run with an active mod saves to `.mechcommander2/mods/<id>/savegame/`. The
  save format does not change and saves are not tagged.
- **Picker: a Mods entry on the main menu.** Picking a game saves the choice
  and restarts the app. No chooser at start: every start goes straight to the
  game played last.

## The choice of game

Order, first found wins:

1. `-mod <id>` on the command line (desktop, or `mc2args.txt` on Android),
2. `MC2_ACTIVE_MOD`,
3. **new:** `ActiveMod` in `options.cfg` (`st ActiveMod = "omnitech"` in the
   `[MechCommander2]` block; the remaster's key name, and its `"-"` for none
   is read as none too).

`gos_ModsInit` reads `options.cfg` itself (a few lines of text, before any
game file is read; the parser is pure and unit tested) because the game's own
`CPrefs` loads after the mods are bound. `CPrefs` keeps the value and writes
it back, so saving the options does not lose it.

A mod asked for by `-mod` or `MC2_ACTIVE_MOD` that is not in `mods/` still
ends the run with exit code 2 (as now: a typo should not play stock unnoticed).
A mod saved in `options.cfg` that is not there any more (folder deleted)
starts stock, with a `[mod]` line saying so, and the saved choice is kept:
an app that cannot start at all is worse than one that starts stock.

## Saves

`savePath` (`code/mechcmd2.cpp`) is `<user dir>/savegame/` with no active
mod, and `<user dir>/mods/<id>/savegame/` with one, its folders made at
start. Everything kept in `savePath` follows: campaign saves (`.fit`),
mission saves (`.ims`), the multiplayer saves, and the Android resume save
(`resume.ims`, `resume.txt`). So:

- the Load list shows the running game's saves only;
- a resume save waits in its own game's folder: switching to another game
  and back finds it again, and another game never starts with it;
- dependency-only layers (`MC2_MOD_DEPS` with no active mod) count as stock,
  as they change no campaign.

Not moved: `options.cfg` (the player's settings: volume, controls, the VR
options) stays one file for all games; `transcripts/` stays shared.

## The picker

(Since 2026-12-17 this list is an ImGui window that also lists each game's
campaigns: `OPTIONS-AND-PICKER.md`, part 2. The button, the games listed, the
saved choice and the restart are as below.)

**Where:** the main menu's "Return to Game" button. At the start menu (no
game to return to: `bDrawBackground`) it does nothing today; there it becomes
**MODS**, when `mods/` holds at least one game to pick. Opened from a mission
it stays Return to Game. Every main-menu layout has that button (stock's
`mcl_mm.fit` Button4, id 94; Omnitech's and MC2X's layouts keep the ids), so
no new art or layout is needed and the button sits where each game's menu
puts it.

**The dialog:** the campaign dialog (`LogisticsSaveDialog`, the list New
Campaign opens) in a third mode, `beginMods()`: title "CHOOSE GAME", the
list, the selected game's description and version in the info text, and OK
reading "PLAY". It works with the controllers as pointers, as the campaign
list does: no keyboard. The edit box shows the selected name and is not
needed.

**The list:** "MechCommander 2" (stock) first, then every `mods/<id>/` that
is a game, sorted by name, the running one selected:

- shown: a folder with a `mod.json` whose `type` is `campaign` or `assets`,
  or a folder with no `mod.json` (the format's "folder name is the id");
- hidden: `type` `dependency` (a layer other mods need, not a game), and
  folders whose name is not a valid id;
- the label is the manifest's `name`, else the id.

**OK:** picking the running game closes the dialog. Another game: `ActiveMod`
is written to `options.cfg` (`CPrefs::save`) and the app restarts.
Cancel closes it. When the running mod was chosen by `-mod` or
`MC2_ACTIVE_MOD` (not by `options.cfg`), the choice would not take, as they
would choose again after the restart: PLAY is disabled and the dialog says
so ("mc2args.txt chooses the game (-mod)" on Android, "The command line
chooses the game (-mod)" on a desktop). The first draft cleared them for the
restart on a desktop; that needed the game to write an `MC2_` variable,
which the legacy-idiom ratchet (#218) refuses outside a gate module, and
one rule on every platform is simpler.

## Restarting

Mods bind once, at start (`gos_ModsInit`), so a new game is a new process.
The game asks for a restart (`gos_RequestRestart()`) and quits as Exit does,
so the options and logs are written; at the end of `main`:

- **Android:** a static `MC2Activity.restart()` starts a small invisible
  activity in its own process (`RestartActivity`, `android:process=":restart"`),
  passing this process's id, and the game process ends (`end_main` already
  `_exit`s). That activity waits for the old process to be gone, starts
  `MC2Activity` again and finishes. (The usual "process phoenix" way: an
  activity started while the app is in front is allowed to start the next
  one, which an alarm or a background start is not.) On the Quest the new
  activity has to take the headset's VR session again; whether that is
  seamless is checked on the headset.
- **Desktop (Linux, Windows):** the game starts itself again with the same
  arguments, less those of this run rather than of the install: `-mod`,
  `-mission` and the network session's flags, with their values (a mission
  or a network game of the old game would start again in the new one). Its
  log first hands stdout back to the terminal (`gos_LogFileHandOver`), so the
  new run's log starts afresh rather than copying itself into this run's
  file. The saved choice then takes (`execv` on Linux; `_spawnv` then exit
  on Windows, each argument quoted by the C runtime's rules). The arguments
  are worked out by pure, tested functions.
- **Automated runs** (`-uismoke`, `-autoexit`, `-bench`): no new process; the
  run prints `[MODS] restart into <id>` and ends with code 0, so a script can
  start the next run and check that the saved choice is used.

## MC2X as a mod

`mods/mc2x/` is made by `scripts/make_mod.py` from a copy of
`~/gd-mc2x-dg` (REAP3 with Dark Gray: Border Worlds added, the folder the
Quest's `.mc2x` app plays) against `~/gd-base`, with `--id mc2x --type
campaign --name "wolfman-MC2X"`. What it should carry: MC2X's FSTs
(`mission.fst` with its campaigns, `art.fst`, ...), its loose `data/`,
`mc2xres.dll` (string table), its `prefs.cfg` (at least 1024x768). The
Windows programs and shortcuts of the install (`*.exe`, `*.bat`, `*.url`)
are left out by `make_mod.py`.

Checks, as in `MOD-FORMAT.md`'s Results: REAP3's and Dark Gray's campaigns
appear in New Campaign (REAP3's are only in `mission.fst`, which the mod
replaces whole; Dark Gray's is a loose `data/campaign/*.fit`); `gos_res` reads `mc2xres.dll` from the mod; `reap3m01`,
`metropolitan` and Dark Gray's first mission run 3000 frames under
`scripts/smoke.sh`; the REAP3 campaign UI walk passes.

## Campaign list: each layer's folder

New Campaign must list a mod's loose campaigns (Omnitech's Clan Wars,
Desert Fox and MW2 Mercs, MC2X's Dark Gray). PR #216 (campaigns as mods)
made the list search every layer's `data/campaign/`; this work relies on it.

## Packaging

- The APK is the stock app only (`com.nicholasthorn.mc2`); no more `.mco` or
  `.mc2x` packages.
- A full APK (`MC2_ANDROID_DATA`) carries stock data only: `build.sh` leaves
  `mods/` out, and the data manifest refuses a `mods/` path
  (`data_manifest::playerFile`), so a mod can never be bundled by mistake and
  an APK update never removes a pushed mod.
- Omnitech and MC2X are mod folders the player pushes once (not
  redistributable). `android/README.md` gets the steps:

```bash
D=/sdcard/Android/data/com.nicholasthorn.mc2/files
adb push <mods folder>/omnitech $D/mods/
adb push <mods folder>/mc2x $D/mods/
```

  then MODS on the main menu. Each mod folder is made on a PC with
  `make_mod.py` from the player's own install.

## Moving the old apps' saves (headset, with the user's OK)

The `.mco` and `.mc2x` apps keep their saves in
`/sdcard/Android/data/<package>/files/.mechcommander2/savegame/`. Android
does not let one app read another's folder, so the copy goes through `adb`:

1. Back up first: `adb pull` each old app's `.mechcommander2/` to the PC.
2. Copy into the combined app: `adb push <backup>/savegame/. $D/.mechcommander2/mods/omnitech/savegame/`
   (and `mc2x`). A resume save (`resume.ims`, `resume.txt`) is left out: it
   belongs to that app's engine version.
3. Files pushed by adb are owned by `shell` and the game cannot overwrite
   them (memory, PR #209 still open). Until #209 is in the build, the game
   can still delete and remake them; saving over a migrated save under the
   same name is what fails, so the steps say to save under a new name, or
   #209 lands first.
4. The old apps stay installed until the user has played the combined app's
   copies. **Never uninstall** to get around anything: that deletes their
   data. Removing them later is the user's call.

The old apps' own data folders are not changed by any of this.

## Pure logic (unit tested first)

In `GameOS/gameos/utils/mod_picker.{h,cpp}` (tests in
`tests/unit/test_mod_picker.cpp`; a file of its own, beside `mod_layers`,
which PR #216 also changes):

- `optionsActiveMod(text)`: the `ActiveMod` value of an `options.cfg`, "" for
  none or `"-"`.
- `entries(folders, stockLabel)`: from (folder name, manifest or none), the
  games to list, in order, with labels.
- `restartArgs(argv)`: the arguments without `-mod <id>`.
- `saveDirs(userDir, activeMod)`: the folders to make, the save folder last.

The UI walk (`code/uismokewalk.*`, tests in `test_uismokewalk.cpp`) gets a
`mods` screen, reached from `mainmenu` (MODS) and left by Cancel, and the
action `mods+play`: it picks the first game that is not running and presses
PLAY; the walk ends there with
`[UISMOKE] done: ...; the game quits to start again`. In a walk `CPrefs::save`
writes nothing, so the choice is not saved: the read side is tested by a run
with `ActiveMod` written into the test folder's `options.cfg`.

## Verification

- Unit tests for the four functions above; `scripts/check.sh`.
- Desktop GL in WSL, in a copy of the test folder with `mods/omnitech` and
  `mods/mc2x`: the stock five-mission smoke unchanged; a UI walk that opens
  MODS, picks Omnitech and ends with `[MODS] restart into omnitech`; the next
  run (no `-mod`) comes up as Omnitech with its saves in
  `mods/omnitech/savegame/`; the Omnitech and MC2X walks as in
  `MOD-FORMAT.md`; a real restart by hand (`execv`) once.
- Quest (only with the user's OK, step by step): install over
  `com.nicholasthorn.mc2` with `install -r` and the 6F:FB key, push the two
  mod folders, pick each game, a save and a load in each, the restart in VR.
  The PR says which of these were done.

## Not in this step

- Switching mods without a restart (the remaster rebuilds its screens live).
- Tagging saves with their mod, or listing other games' saves.
- A picker in the Options screen, or at first start.
- Retiring the `.mco` / `.mc2x` apps (the user's call after migrating).
