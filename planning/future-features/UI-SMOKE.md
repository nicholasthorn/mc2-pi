# UI smoke tests (menu screens)

Proposed 2026-10-31. Slices 1 and 2 built 2026-10-31 (`-uismoke`, see "Slices").

## Problem

Smoke runs and `-bench` go straight into a mission (`-mission <name>`), so no
automated run ever opens a menu screen: main menu, logistics (mission
selection, briefing, mech bay, mech purchase, mech lab, pilot ready,
salvage), the Mechlopedia, options, load/save, the tutorial. Those screens
read most of the game's data that missions do not (purchase lists, variants,
component and pilot tables, every name and description string), so data bugs
and `STOP`s there go unseen. Cases so far:

- MechCommander Omnitech's purchasable vehicles and buildings were missing
  from logistics until PR 17, and nobody has seen them on screen since.
- The `STOP`/`Fatal()` plan in `planning/PROGRESS.md` needs the screens smoke
  never opens exercised now that `STOP` ends smoke runs (`MC2_STOP_EXITS`).
- Many cppcheck and uninitialised-member fixes landed in these screens
  (`LogisticsScreen` copy/assign, `OptionsXScreen`, mech lab, the tutorial
  button, `logisticsdata`) and were only ever built, never run.

## Scope

In:

- A walker in the game, run headless under Xvfb + llvmpipe by
  `scripts/smoke.sh` with the same failure rules as missions (crash, hang,
  non-zero exit, GL error, `STOP: `, sanitizer errors).
- Walks through: main menu, the four options tabs, new campaign through its
  logistics screens (slice 1); then the tutorial, salvage / mission results,
  Mechlopedia, load/save, single mission; then mod data (`~/gd-mco`).
- Screenshots per screen for a person to look at (later slice).

Out:

- Pixel comparison against reference images: llvmpipe, Mesa versions and the
  Pi's V3D differ slightly, so it would be flaky. Screenshots are for eyes.
- Multiplayer screens (networking is stubbed).
- Testing gameplay input (mission orders); `-bench` scenarios cover missions.

## How the game reaches these screens

- `code/mechcmd2.cpp`: without `-mission`, `InitializeGameEngine` calls
  `logistics->start(log_SPLASH)`, which creates `MissionBegin`
  (`code/missionbegin.cpp`). With `-mission` it skips all of this
  (`log_STARTMISSIONFROMCMDLINE`).
- `MissionBegin` owns the main menu (`MainMenu`, shown while `bSplash`) and a
  5x3 grid of `LogisticsScreen`s, `screens[x][y]`: mission selection (0,1),
  briefing (1,1), mech bay (2,1), pilot ready (3,1), mech purchase (2,0),
  mech lab (2,2), loading (4,1). A screen leaves by setting its status
  (`NEXT`, `PREVIOUS`, `UP`, `DOWN`, `MAINMENU`); `MissionBegin::update()`
  then moves `curScreenX/Y` and plays a slide animation.
- Buttons: `aButton::update()` sends its parent
  `handleMessage(aMSG_LEFTMOUSEDOWN, id)` on a click; every screen's
  `handleMessage` switches on the id (`MB_MSG_NEXT` = 50, `MB_MSG_PREV`,
  `MB_MSG_BUY`, `MB_MSG_CHANGE_LOADOUT`, main menu `MM_MSG_*` = 90..99).
- Main menu "New Campaign" opens `LogisticsSaveDialog::beginCampaign()` (list:
  campaign, tutorial); OK calls `LogisticsData::startNewCampaign()` and the
  main menu returns `RESTART`, which opens mission selection.
- Main menu "Options" runs `OptionsScreenWrapper` / `OptionsXScreen` inside
  the main menu (`bOptions`): four tabs (graphics, audio, gameplay, hot keys;
  buttons 200..203), OK (`YES`, saves prefs) and Cancel (`NO`, reloads them).
- Mission results and salvage (`log_RESULTS`) only follow a played mission.
- `-autoexit N` (`gameosmain.cpp`) counts frames from
  `gos_MarkGameplayStarted()`, which `code/mission.cpp` calls on a mission's
  first frame; since #19 an automated run ignores real input, pins the cursor
  at the centre and runs windowed.

## Approach (chosen)

`-uismoke <walk>`: a comma-separated list of screens, starting at `mainmenu`.
A step can also be `<screen>+<action>`: an in-screen button pressed once the
screen has been held, then the screen is held again (`buy` on `mechpurchase`,
`add` on `mechbay`, `pilot` on `pilotready`).

```
./mc2 -uismoke mainmenu,singlemission,briefing,mechbay,mechpurchase+buy,mechbay+add,mechlab,mechbay,pilotready+pilot,mission
```

- **The walk** (`code/uismokewalk.cpp`, pure logic, unit tested in
  `tests/unit/test_uismokewalk.cpp`): parses the names, checks that each pair
  of neighbours has a button between them (`uiRoute()`), and per frame, given
  the screen that has settled, says: wait, "shown", press this, done, or
  timeout. Each screen is held for 60 frames (so it updates and renders for a
  while, transition animation included) and must stay up all that time; a
  screen that does not settle within 60 s (real time) after the press that
  should open it fails the walk. A failed walk also exits with status 1
  (`gos_SetExitCode()`).
- **The driver** (`code/uismokedriver.cpp`, game glue like
  `benchdirector.cpp`): called once per frame from `DoGameLogic()`. Works out
  the settled screen from `MissionBegin`/`MainMenu`/`OptionsXScreen` state
  (a `friend` line in each class, no new accessors) and presses buttons by
  sending the screen the same `handleMessage(aMSG_LEFTMOUSEDOWN, id)` a click
  sends, but only if the button exists and is enabled, so the walk can only
  go where a player could. Prints `[SCREEN] <name> shown` (and
  `[ACTION] <screen>+<action>` for an in-screen press), then
  `[UISMOKE] done: ...` or `[UISMOKE] FAIL: <why>`, and quits.
- **GameOS** (`gameosmain.cpp`): parses `-uismoke` and hands it to the game
  through `gos_GetUiSmokeWalk()` (as `-benchscenario`), and makes the run an
  automated one (input ignored, windowed). Nothing game-specific lives there.
- **smoke.sh**: `--ui "<walk> <walk> ..."` (default: the two walks of slice
  1, below; `--ui ""` skips). On MechCommander Omnitech data (its loose
  `data/art/mcl_mm.fit` has a `[HiresOffsets]` block) walk 1 ends
  differently: Omnitech's new campaign opens mission selection with no
  mechs, so it goes on through the briefing and mech bay, buys a mech,
  adds it, gives it a pilot and launches. A walk passes when the game
  exits 0, prints `[UISMOKE] done`, shows exactly the walk's screens in
  order, and logs no error lines (`BAD`, same as missions). `check.sh --level
  batch` and the nightly `smoke.yml` get it with no change.

Why messages, not a scripted cursor (the earlier proposal): since #19 an
automated run ignores the mouse and keyboard on purpose; a message press does
not depend on resolution, button layout or frame timing; and a failure says
which button was missing or disabled. What it skips is `aButton`'s own hit
test and press animation, and anything a screen does only on hover. If that
ever matters, a later slice can move the pinned cursor to the button centre
and synthesise a click in `gos_input.cpp` instead; the walk logic stays.

Alternative rejected: `xdotool` from outside. Fixed screen positions and
wall-clock timing break on a resolution change or a slow Pi frame, and it
cannot say why a click did nothing.

## What slice 1 found about the stock data

- **New campaign goes straight into mc2_01.** Its `[Group0Mission0]` has
  `PlayLogistics = 0`, so OK in the campaign dialog loads the mission (the
  loading screen, `screens[4][1]`); mission selection and the rest only come
  after a mission is won. The walk reaches gameplay this way (`mission`).
- **Single missions come from campaign saves.** `MPLoadMap::seedDialog()`
  lists `data/missions/*.fit` on disk (none: built data keeps them in
  `mission.fst`) plus every mission the newest save in `savePath` has reached
  (`seedFromCampaign()`). A clean install offers none. `smoke.sh` gives each
  walk a temporary `XDG_CONFIG_HOME` holding `tests/smoke/campaign-save.fit`
  (only `[General]`: group 2, so mc2_01 and mc2_02); the driver picks the
  last, mc2_02, which has logistics. The temporary directory also keeps
  walks away from the real `~/.mechcommander2`. It must be lower case: the
  game lowercases the save path (`FullPathFileName::init`).
- **A single mission starts with no mechs.** The mech bay selects nothing,
  so "Change Loadout" (mech lab) is disabled, and pilot ready's "Launch" is
  disabled with no force. Both need a mech bought first (done in slice 2).

## Slices

1. **Built (2026-10-31):** walker, driver, `smoke.sh --ui`, two default
   walks. (1) main menu, options (4 tabs, Cancel), new campaign dialog, into
   mc2_01. (2) single mission dialog (mc2_02), briefing, mech bay, mech
   purchase, back to the mech bay, pilot ready, back to the mech bay and
   briefing.
2. **Built (2026-10-31):** in-screen actions (`<screen>+<action>`): `buy` on
   mech purchase (`MB_MSG_ADD` on the first variant that fits the mission's
   drop weight and the C-bills), `add` on the mech bay (`MB_MSG_ADD`, the
   mech it selects into the force), `pilot` on pilot ready (`PR_MSG_ADD`,
   the selected pilot into the selected slot), `mech` on pilot ready (the mech
   view, as a click on a slot with no pilot). `MC2_UISMOKE_HOLD=<frames>`
   holds each screen longer, to grab pictures of them from the X server.
   Only `buy` picks a list item
   itself: the variant `begin()` selects may not fit (MechCommander
   Omnitech's `a_0_2` takes 65 t and lists an Atlas first, so "add" then
   stays off); the others use what `begin()` selects. The purchase screen
   is left with Accept
   (`MB_MSG_NEXT`): its Back sells back everything bought there. Default walk
   (2) is now: single mission (mc2_02), briefing, mech bay, purchase + buy,
   mech bay + add, mech lab (Cancel), mech bay, briefing, mech bay, pilot
   ready + pilot, Launch into mc2_02. Still to come here: changing a weapon in
   the mech lab, selling, more than one mech, picking a list item other than
   the default.
3. **Built (2026-11-01):** the tutorial. `campaign+tutorial` picks the
   new campaign dialog's entry whose file name is "tutorial" (it lists
   campaigns by display name); OK opens mission selection with the five
   tutorials (`tutorial.fit`: `PlayLogistics = 0`, no salvage or
   promotion). Each launches from mission selection (`missionselection,
   mission`, "Next"), and a win goes straight back there
   (`mission,missionselection`). The tutorial's logistics brain did not
   fight the pinned cursor. Default walk 3 wins tut_01 to tut_04 and
   launches tut_05: winning it would end the campaign (the final video,
   no results), so the driver refuses that win
   (`LogisticsData::isLastMission()`; `campaignOver()` only turns true
   once the win is counted). It runs on stock and Omnitech data.
   `campaign+pick` picks any campaign by file name, from
   `MC2_UISMOKE_CAMPAIGN` (a walk cannot carry a name with spaces): how
   `scripts/walk_campaigns.sh` walks Omnitech's campaign packs
   (`MOD-COMPAT.md` item 13). It refuses a campaign whose display name an
   earlier one has: OK looks campaigns up by that name.
   The mech lab: `mechlab+swap` picks another variant (logs it and carries
   on if the list holds no other), `mechlab+own` the mech's own again, and
   `mechlab+accept` makes the next step leave by Accept rather than Cancel.
   A screen can repeat in a walk when the repeat has an action
   (`mechlab+swap,mechlab+own`). Default walk 2 does these; Accept with no
   change left the lab holding the variant it had just freed. The driver,
   pressing from outside the screen's update, drew it in the slide out; a real
   click ends the screen first, so no player route to the crash was found.
4. **Built (2026-11-01):** out of a mission. `mission` leads to `salvage`,
   `pilotreview` or `promotion`: once the mission has been held, the driver
   sets `scenarioResult` to a big win, as `Mission::update`'s
   Ctrl+Alt+Shift+W cheat does (a campaign mission only: a single mission
   ends at the main menu). `MissionResults` then shows salvage (Done, id
   101), pilot review (Done once the screen and its pilot list have slid
   in; it sends `aMSG_DONE`) and, over pilot review, a promotion dialog for
   each pilot who gained a rank (`promotion+skill` checks the first
   specialty skill, then Confirm), then mission selection. The mission's
   data can skip salvage or pilot review: stock mc2_01 skips salvage;
   mc2_02 shows salvage and promotes a pilot. Default walk 1 now wins
   mc2_01 and mc2_02 through all of these; on Omnitech it wins its first
   campaign mission (salvage, pilot review). A walk cannot list one screen
   twice in a row, so a mission that promotes two pilots cannot be walked
   yet. Still to come: picking salvage, a lost mission
   (`mis_PLAYER_LOST_BIG`), the campaign's end (its last mission plays the
   final video, no results; the driver refuses that win).
5. **Built (2026-11-01):**
   - Mechlopedia: `mechlopedia-mechs` ... `mechlopedia-history`, its six
     tabs (`ENCYCLO_*` buttons), from the main menu ("Encyclopedia"; it
     opens on the tab it last showed) and back with its "Main Menu",
     which returns where it was opened from.
   - Main menu from a logistics screen and back: mission selection,
     briefing and mech bay to `mainmenu` (`MB_MSG_MAINMENU`), and "Return
     to Game" back to the same screen.
   - Save and load: `save` and `load`, from the main menu reached from a
     logistics screen in a campaign (Save is off otherwise). `save+name`
     types "UiSmoke 1" (the dialog suggests the first save in the list,
     and saving over one asks first), then Save writes it into the walk's
     temporary config directory and goes back to the logistics screen.
     The driver saves only when smoke.sh sets `MC2_UISMOKE_SAVES` (it does
     for its throwaway config directories), so a walk run by hand cannot
     write into a player's saves. `load+pick` picks that save from the
     list and checks that its details show, `load+delete` deletes it (the
     last step of walk 1). After `load+pick`, Load restarts the campaign at
     mission selection; from the start menu, `load,mainmenu` is Cancel.
   - The mission's options: `mission,options-graphics` sets the flag
     Ctrl+O sets (`bInvokeOptionsScreenFlag`), and Cancel goes back to
     `mission`; the driver tells it from the main menu's options by
     which wrapper is up.
   Default walk 1 now does all of these, on stock and Omnitech data.
6. Screenshots per screen (reuse `bench_capture` / `tga_writer`). The
   default walks already run on the Omnitech data folder (2026-11-01).

## Verification

- Unit tests: walk parsing, routes, wait / hold / act / timeout sequencing.
- Each walk passes headless under GL and GLES builds (`smoke.sh`), and under
  the sanitized build in `smoke.yml`.
- A broken walk (unknown screen, no route, disabled button) fails with the
  reason in the log and in smoke's FAIL line.

## Open questions

- Should the walks also run on mod data in CI, or only locally?
- Hold length: 60 frames is enough to render each screen and its slide; a
  longer hold would catch slow leaks, at more CI time.
