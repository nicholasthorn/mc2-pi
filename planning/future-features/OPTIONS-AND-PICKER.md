# More options, and the mod and campaign picker

Status: landed: MORE OPTIONS in #300, the picker in #301 (2026-12-17). The rest of item 17 of `REMASTER-ALIGNMENT.md`, on the
ImGui overlay (`GameOS/gameos/gos_overlay.h`, #288), after the GAME RULES
screen (#291). Two pull requests: the options window, then the picker.

## Problem

- Some settings work but have no control: they are changed by editing
  `options.cfg`, or by an environment variable. On the Quest that means a
  file on a PC and `adb`.
- The MODS list (`QUEST-ONE-APP.md`, #224) chooses a game, but not a campaign.
  To play Clan Wars from stock you pick Omnitech, wait for the restart, open
  New Campaign and find it there. Nothing says beforehand which campaigns a
  mod has.

## What the remaster does

At `c5bc87466`, read only:

- `GuiRuntime/GraphicsOptionsWindow.cpp`: a window (Ctrl+Shift+G) of renderer
  settings and developer tuners. Nearly all of it belongs to their Vulkan
  renderer (reflections, shadow maps, anti-aliasing, VRAM tiers) and has
  nothing to act on here.
- `options.cfg` keys with a counterpart here: `VSync` (0 off, 1 on, 2 fast),
  `ScrollSpeedMult` and `ZoomSpeedMult` (multiply the mission camera's
  speeds; they have no control for them either), `FogPos`, `FullScreen`.
- `GuiRuntime/PlayerFrontEnd.cpp`: their New Campaign list shows the campaigns
  of every installed mod, grouped. Picking one from another mod mounts that
  mod in the running session and rebuilds the screens.

We take the key names and the idea of one list over every mod. Mounting a
mod without a restart is not taken: ours bind once, at start, and the restart
already works on every platform.

## Part 1: MORE OPTIONS

A button on the options screen's Graphics tab, left of DEFAULT, opens an ImGui
window over it, as GAME RULES does from the Gameplay tab. The original tabs
stay as they are, with every control they have. The window holds only settings
with **no** control there, so no setting has two.

| Setting | Key | Applies | Shown |
|---|---|---|---|
| View distance, 0 to 100% | `FogPos` (stock's) | at ACCEPT, in a mission too | always |
| Scroll speed, 50 to 300% | `ScrollSpeedMult` (theirs) | at ACCEPT, in a mission too | always |
| Zoom speed, 50 to 300% | `ZoomSpeedMult` (theirs) | at ACCEPT, in a mission too | always |
| Full screen | `FullScreen` (stock's) | at ACCEPT | a window on a desktop |
| Vertical sync | `VSync` (theirs) | at ACCEPT | not in a headset |
| Tabletop view | `VRTabletop` (ours) | at ACCEPT, in a mission too | a headset that can show the room |
| Monitor | `DisplayNumber` (ours) | at the next start; the window says so | a desktop with more than one |

- "Tabletop view" was a check box the engine added to the Graphics tab, in the
  row under the hardware rasterizer. Omnitech's own layout has its FORCE
  RESOLUTION box in that row, so the two were drawn on top of each other. A
  mod may put anything anywhere on a tab, so what we add goes in this window
  instead; only its button, and GAME RULES' on the Gameplay tab, stand in the
  2001 layout, in places that stock, Omnitech and MC2X leave free.
- The window edits a copy. OK keeps it with the other options; the options'
  ACCEPT applies and saves them, CANCEL drops them: the same rule as GAME
  RULES and the difficulty. DEFAULTS sets this window's own settings back.
- DEFAULTS takes the values of `data/orgprefs.cfg`, as the tab's DEFAULT does;
  for a key that file does not have: both speeds 100%, vsync on, first
  monitor. Theirs doubles both camera speeds by default; ours keeps stock's.
- `VSync`: 0 is off, 1 and 2 are on. A 2 from their file is kept as long as
  the player does not change it. `MC2_VSYNC=0` still forces it off, and the
  window then says so.
- A scroll speed multiplies `scrollInc` where the camera scrolls and zooms, not
  when a mission loads, so ACCEPT in a mission takes at once. It covers the
  keys, the screen's edge, the drag joystick and the VR sticks, which press
  the same keys. The camera's tilt and rotation are not changed.
- A camera speed in `options.cfg` that is out of range is brought into it, and
  one that is no speed is 100%. The other keys are read as before.

### Settings left out

- **No effect in this engine:** `Brightness`, `SaveTranscripts`, `Tutorials`,
  `AsyncMouse`'s thread. A control that does nothing is worse than none. They
  stay in the file.
- **The VR interface panel's size and place** (A held, with the left stick;
  not saved today). Saving it wants judging in the headset, and the table view
  and the normal view need a place each. A later step.
- **Test and bench switches** (`MC2_*`): not for players.

## Part 2: the picker

The MODS button opens an ImGui window in place of the 2001-style list. It is
the same picker, extended: the button, `gos_ModEntries`, the saved `ActiveMod`,
the restart and the saves per mod are #224's and stay. The old list
(`LogisticsSaveDialog::beginMods`) goes, so there is one picker.

- **Left:** the games: MechCommander 2, then the mods, the running one picked at first.
- **Right:** the chosen game's description and version, then what to start:
  "Main menu" (chosen at first), or one of that game's campaigns.
- **PLAY:**

| Picked | What happens |
|---|---|
| the running game, main menu | the window closes |
| the running game, a campaign | the campaign starts, as from New Campaign |
| another game, main menu | `ActiveMod` is saved, the app restarts (as today) |
| another game, a campaign | the same, and the new run starts that campaign |

- A game fixed by `-mod` or `MC2_ACTIVE_MOD`: the others cannot be played from
  here and the window says where to change it (as today). The running game's
  campaigns still can.
- New Campaign is unchanged: it lists the running game's campaigns.

### Starting a campaign after the restart

`StartOnBoot` in `options.cfg` (the remaster's key name, from when it too
restarted) holds the campaign's file name. The next run takes it once, as it
starts: clears it and saves. Its main menu then skips the intro and starts the
campaign. It is cleared
**before** the campaign starts, so one that crashes does not start again every
time. A name with a path in it is ignored. A campaign that is gone or broken
leaves the player at the main menu, with the reason in the log.

On the Quest that start does not resume a mission the system closed (the
resume save): the player has just asked for something else. The save stays for
the next start, unless a campaign mission is put in the background before that.

### Which campaigns a game has

The files New Campaign would list if that game were running: the loose
`data/campaign/*.fit` of the game folder and of the game's layers (the mod and
its dependencies), then those inside the fast files, reading a mod's own copy
of an archive in place of the stock one. The first layer that has a file names
it. The title is `CampaignName`, or the string `NameID` (stock's two), or else
the file name. New Campaign and the picker use one function for this (so New
Campaign now lists loose files by name, and a campaign file with no title under
its file name, where it stopped the game).

### Desktop and Quest

The same window and the same rules. The differences are #224's:

| | Desktop | Quest and phones |
|---|---|---|
| Restart | the program starts itself again | `RestartActivity` |
| Fixed game | the command line | `mc2args.txt` |
| Pointer | mouse, or the keyboard's arrows and Enter | controller ray, or a finger |

### Left out

- **Add-ons stacked on a game** (the remaster's `ModDeps` and its MODS
  column). Not every data mod works on every other (`magic-brain-1.45` as a
  plain layer stops the game without its generated warriors), and nothing in
  `mod.json` says which do. `MC2_MOD_DEPS` still does it by hand.
- Switching without a restart.

## Reading and reaching it

Both windows follow GAME RULES: 600 units high, the overlay's 17-unit font,
rows of 30 units or more and buttons 34 high, a scroll bar 22 wide, sliders on
notches so that a shaky pointer lands on round values. No text entry and
nothing that needs hovering: a help line shows what the pointer, or the
keyboard's frame, is on, and after a press it stays.

## Code

- `code/more_options.h` (pure, tested): the settings, their ranges, notches
  and texts, and which are shown.
- `code/moreoptionsscreen.*`: draws it.
- `code/campaign_list.h` (pure, tested): a campaign's title from its text, the
  merge of the sources, the check of `StartOnBoot`, what PLAY does.
- `code/campaigncatalog.*`: reads the folders and archives.
- `code/gamepickerscreen.*`: draws the picker.
- `-uismoke`: `moreoptions` from `options-graphics`; `mods` as before, with
  `mods+campaign` as well as `mods+play`.

## Verification

- Unit tests for the pure parts; `scripts/check.sh` on desktop GL and GLES.
- The walks on both, with pictures.
- In a copy of a test game folder: each setting set and read back from
  `options.cfg`; from stock, an Omnitech campaign picked, and the next run
  starting it.
- A person: a real display, the Quest, a phone (`HARDWARE-TESTS.md`).
