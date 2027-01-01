# Hardware and in-game tests to run

Checks CI and the headless smoke cannot do: they need a real display, a
person looking or listening, the Pi, Windows, or a headset. Agents do not
launch the game in a window or run anything on the Pi without asking
(`.claude/rules/testing-conventions.md`), so these collect here until someone
runs them.

When one is done, tick it, add the date, the machine and the result, and
put a line in the log (`log/`). Add new ones when a PR leaves something
only a person can check; say which renderer each needs.

Renderers: **GL** is a desktop GL build (`MC2_GLES=OFF`), **GLES** a GLES build
(`MC2_GLES=ON`, on the Pi or under `LIBGL_ALWAYS_SOFTWARE=1` on a PC).

## Network transport

- [ ] **Windows to Quest, or Windows to Linux** (#113). Windows uses BCrypt and the
      others BoringSSL, so this proves their handshake agrees, which CI does not
      (each job runs both ends on one platform). `net_ping server 27900` on one,
      `net_ping client <its address> 27900` on the other; both ways round. On a
      Quest: `scripts/android/net_ping.sh`. Allow UDP through Windows' firewall.

## Multiplayer

- [ ] **Two machines on one network, in windows** (phase 2). GL on both, then a Pi or GLES
      build on one. On one: `./mc2 -mission mc2_m08 -nethost 2 -netlisten 27815`. On the other:
      `./mc2 -mission mc2_m08 -netjoin <its address>:27815`. Allow UDP 27815 through a firewall.
      Order units on both, from both. Do the other side's mechs walk smoothly, or stutter and
      warp? Do shots, hits and explosions look right on the client? That answers whether the
      legacy movement stays. Quitting mid-game is not expected to be tidy yet.
- [ ] **A Windows peer** (phase 2). The same, one end on Windows: also proves the BCrypt
      handshake in the game (see "Network transport").
- [x] **A Quest as host and as client, unworn** (2026-11-05, Quest 2, PC in WSL, home Wi-Fi): played
      and measured, with armour never differing. See "On a Quest 2" in `future-features/NETWORKING.md`.
      `-netjoin wait` on the Quest and `-netcall <its address>` on a host in WSL, which it cannot reach.
- [ ] **A game found on the network** (phase 4). Two machines on one network, the same data:
      `./mc2 -mission mc2_m08 -nethost 2 -netlisten` on one, `./mc2 -mission mc2_m08 -netjoin lan` on
      the other. It should find and join within a few seconds. A Quest as each end, as its Wi-Fi drops
      broadcasts without the lock in `MC2Activity`. Then a router with client isolation, which should
      fail to find it, and joining by address is the way round. WSL cannot host for this (NAT).
- [x] **Join by address from the screens** (TCP/IP tab; 2026-11-23, Quest 2 hosting from the menu,
      PC in WSL with NAT joining, home Wi-Fi). The PC asked 192.168.86.76, joined the Quest's lobby
      as commander 2 and played `mc2_m02a` (2400 turns, weapon fire both ways); same data hash on
      both. The Quest ran a build without this branch, so its own "Host IP address" was still empty.
- [x] **The host's address on a Quest** (#179; 2026-11-23, Quest 2, a build of `ar-tabletop` with
      #179 and #181 merged in): hosting from the menu, its parameters screen shows the headset's
      Wi-Fi address.
- [ ] **The host's address on a PC** (#179). A PC host from
      the menu, in Windows or with WSL's networking mirrored: its screen shows its LAN address, with
      no "(WSL)", and the Quest finds it on Local Network. A WSL host in NAT shows "(WSL)" after its
      address (seen in WSL's log on 2026-11-23, not looked at on screen). A host's firewall must let
      in UDP 27816, where it answers the search, as well as the game's port (27815 and up).
- [ ] **Support and results, seen** (phase 3). In windows, each side: press a support button and
      click (repair truck, scout, minelayer, guard tower), watch the VTOL and the vehicle arrive on
      both screens; order the truck to repair; down a mech and call the Karnov; check the points on
      screen after each, and after the Stop button. At the end, the results screen: names, team,
      laurels on the winner, and Close (from `-mission`, it quits; from the menu, back to the
      connection screen). Tests check the state of all this, not how it looks.
- [ ] **A game from the main menu, by hand** (phase 4). Two windows or machines, no flags. Multiplayer,
      Local network: host on one (name it, Load Map), Join on the other, pick the game. On the
      parameters screen: is everything readable, do hidden buttons leave odd gaps, does each player's
      team list work, does the client's Ready press and show on the host, does Launch count down and
      stop if someone un-readies? Are the two sides in different colours in the mission? Then leave a
      lobby each way, and play a second game after the results. On the prefs screen: a name, base and
      stripe colours, the mech turning in them, a colour someone has being refused, Cancel; does the
      insignia list work (each player's insignia is not sent to the others yet)? A test walks all this
      by calling the screens' handlers, and sets a client's ready itself, so the mouse is not covered.
      Also: the connection screen opens on Local Network with the Zone and TCP/IP tabs off; the host
      options that do nothing yet are hidden, and is what is left tidy (labels with no controls)? The
      load screen while waiting for a slower machine; close the host in play: does the client get to
      the main menu with a message? A client with another version of a map: the message, and Ready off.
- [ ] **Mech selection in a game from the main menu, by hand** (phase 4). As above, but the host
      unticks Quickstart and sets the C-Bills (and the drop weight) before Launch. Each player then
      goes through the briefing, buys mechs, puts them in the force, gives each a pilot and presses
      Launch on the pilot screen, which waits for the other. Does each screen show the right C-Bills
      and drop weight, can a client not change them, and does the first to launch see it waiting? In
      the mission: are each side's mechs the ones bought, with the pilots given, in its colours, on
      its side of the map? Two players who buy several mechs each: do they start apart, not on top
      of each other? A test walks this with one mech each, by the screens' handlers.
- [ ] **Chat and C-Bills per player, by hand** (phase 4). In the lobby, type a line on each side:
      does it show on both, with the right name and colour? A team line: does only that team see it?
      As host, change one player's C-Bills with the spinners on their row: does that client's mech
      bay have that much to spend, and does changing the amount for everyone then reset it? With
      Quickstart off, does the pilot screen say "X is ready to launch." on the other side when one
      launches, and does a client see the host's "about to start" line on Launch? Chat in play
      (Enter): does it reach the other side?
- [ ] **The same on a Quest, by controller** (phase 4). Whether the screens can be used at all.
      The Quest's multicast lock is still held for the app's whole life.
- [ ] **A Quest in a network game, worn.** Same as above with someone in it: do the other side's
      mechs look right, do orders given by hand with the controllers work, and does taking the headset
      off and on leave the game running? Also whether the app quits by itself at the end.

## In the game (any PC with a display)

- [ ] **The mech bay's difficulty line** (PR #235, GL and
      GLES). Start the stock campaign, open the mech bay with a lance in it:
      "ESTIMATED DIFFICULTY: <tier>" shows in the bottom bar right of BACK, in the
      chassis label's font, and does not overlap NEXT or the bar's art; hovering it
      puts its explanation in the help line. An empty force group, and a mission
      that is not one of the stock campaign's 24, show no line.
- [ ] **Move in formation** (branch `formation-aim`, GL). Select a lance standing in
      some shape, press the "fire from current position" button (or hold C) and click
      the ground: the cursor is the move cursor, and each unit walks to its own place
      around the click, the shape kept and not turned. A unit far from the rest comes
      in to 20 cells of the centre. C over an enemy still attacks without moving, and
      F (force fire) still fires at the ground.
- [ ] **Called shots and their label** (branch `formation-aim`, GL). Select a mech with
      a direct-fire weapon, hold keypad 8, 2, 5, 4 or 6 over an enemy mech: "Aim at
      Head / Legs / Arms / Left Arm / Right Arm" shows in yellow above its health bar,
      and goes when the key is let go; a click gives the aimed attack (the hit
      location in `mc2.log` debug lines, or watch that part's damage). No label over a
      vehicle or with only missiles selected (the cursor says no). Options' hot keys
      and F1 list the two new arm keys.
- [ ] **Called shots by rule** (#282, GL). In `options.cfg` set
  `l GameRulesCalledShots = 0`, start a campaign mission, select a mech and hold
  numpad 2, 4, 5, 6 and 8 over an enemy mech: the refused cursor, no "Aim at ..."
  label, and a click gives no aimed order. Then `= 1` in a new campaign: aimed
  shots are accepted and hit the called part clearly more often than with `= 2`.
- [ ] **Weapon ranges and damage by rule** (#286, GL). In `options.cfg` set
  `l GameRulesRangeLaserLong = 400` and `l GameRulesDamageScale = 200`, start a
  new campaign with a long-range laser mech: it opens fire from about twice the
  usual distance, and enemies fall in about half the hits. Enemy laser turrets
  may fire from further out too, up to their type's engagement radius.

- [ ] **Mouse wheel on lists** (branch `ui-wheel-scroll`, GL): the wheel over a list
      with a scroll bar (mech lab, pilots, briefing text, encyclopedia, load and save,
      the options' hot keys) scrolls it the right way, an item at a time, and the
      scroll bar's thumb follows; over anything else nothing changes.
- [x] **Mouse after Alt+Tab, WSLg** (#179, GL; 2026-11-23, Windows 11, WSLg, full screen
      800x600). Under WSLg each grab made the window lose focus at once (`[INPUT]` lines: focus
      gained, then lost, with no Alt+Tab between), so after Alt+Tab back or a click the game had
      no focus, ignored input and showed the cursor; and a grab never held the pointer in a
      window there. With no grab (then `MC2_NO_MOUSE_GRAB=1`, now `MC2_MOUSE_GRAB=0`), Alt+Tab
      away and back worked, focus following only the person's own switches. With the game never
      grabbing in WSL (92187fa5, no switch) Alt+Tab away and back worked too. Since then only
      WSLg's own display skips the grab; run it once more there.
- [ ] **Mouse grab unchanged off WSLg** (#179, GL). On Windows and on native Linux (an X11
      session): in a mission, the mouse is held in the window, and after Alt+Tab away and back it
      is held again. The log has no `the mouse is not grabbed from now on` line.
- [ ] **An X11 game on another Wayland desktop** (#179, GL or GLES). A Linux Wayland session
      (GNOME, KDE) and the Pi's desktop (bookworm: Wayfire or labwc) run the game through
      XWayland, as WSLg does. Alt+Tab away and back in a mission, then `grep -a INPUT
      last-run.log`: if focus went the moment the game grabbed, the log says `the mouse is not
      grabbed from now on`, and after one more click the game should work. Either way, note
      which it was here.
- [ ] **Play the testbed mission** (`mission-testbed`). Install it into a copy of
      the game directory (`campaigns/testbed/README.md`), then New Campaign: buy
      and launch, and play tb_01 by hand. The three text messages show in the
      chat area at the right moments, the relief lance only comes once the
      hangar falls, and it feels like a mission rather than a test. Only an
      autoplay run has finished it so far.
- [ ] **Watch and hear the testbed's media** (`media-spike`, #195). Install with
      `--campaign --media` on the PC, and on the Quest. New Campaign: the intro
      plays full screen with the narrator (Narrator, Command, Flash and Chopper
      are four different voices); mission selection's pane plays the briefing
      over the labelled map; in the mission, each radio call shows the pilot's
      video in the comms window with the voice radio-filtered and in sync. The
      win's call ends before the mission does (finding 17). Note any voice that
      sounds wrong for its character. 2026-11-30, Quest 3, with the #201 art:
      the voices judged great and the quality good; still to note: the
      briefing pane, the radio video, the win's call, and the PC.

- [ ] **No CD dialog when a pilot talks, Windows** (#136). With data built
      `--no-movies` (the Windows `-full` package), play `mc2_01` until the first
      pilot message: no "insert the CD" box, and the video box beside the pilot
      stays empty. CI's smoke runs only on Linux, where the box never showed.
- [ ] **HUD at 1920x1080 and 2560x1440** (`hud-centre`). The HUD is centred. Click
      the force icons, minimap and command buttons: each reacts where it is
      drawn. A pilot video shows at the top right, framed, not off-screen. GL or
      GLES. CI and screenshots show the position, not the clicks or the video. The
      video's caption now sits under it, on screen; at 1920 it is off to the left.
      The win or lose banner is centred, also with Omnitech at 1920.
- [ ] **Omnitech at 1920x1080** (`hud-centre`). A mission plays, on its 1600 layout,
      with the same checks.
- [ ] **Multiplayer host in a window** (#110). `./mc2 -mission mc2_m08 -nethost 2`:
      the mission loads and plays, units fight, and moving the camera away
      changes nothing visible when you come back. Do not expect a clean quit:
      leaving through the menu is known to crash in `MPStats::render` until
      phase 3. GL and GLES.
- [ ] **Dragging a mech out of the force group** (`fix/noticed-bugs`). In the
      mech bay, drag a force-group mech onto the mech list at the same height
      as the force-group icons: it must leave the force group. Then drag one
      from the list onto the icons: it must join. GL or GLES. `./mc2`, then the
      logistics screens.
- [ ] **Mech colours stay put on an LOD change** (#43). Zoom in and out on
      your mechs and some vehicles: the paint must not switch to swapped
      colours. GL and GLES. `./mc2 -mission mc2_01`
- [ ] **Tutorial cursor** (#43). In the tutorial's "move the mouse to this
      button" steps the cursor lands on the button, not in the window's
      corner. Also on a HiDPI or scaled display if one is available.
- [ ] **Graphics options resolution list** (#53). Options, Graphics: each
      resolution appears once; choosing one and pressing OK saves it, and
      Reset selects the saved one again.
- [ ] **Pilot auto-assignment** (#64). In logistics, let the game assign
      pilots: a higher-ranked free pilot is picked before a lower-ranked one,
      even one with better gunnery.
- [ ] **PR #9 fixes**: infantry, the font texture, `MemoryStream`; air-strike
      bombers render light grey, not compared with the intended art. (10-31)
- [ ] **Terrain blend caches** resized to the current size: check on screen.
      `.txm` cache names do not include their size and every mission shares
      them. (10-31)
- [ ] **Units keep moving after a load** (`fix/saved-path-sizes`). Save mid-mission with units walking a long way, load it: they carry on to their goals, and the log has no line starting "Saved".
- [ ] **Loading a saved game** through the size-checked pathing reader
      (`saveload.cpp` also exits on `badLoad`). (10-30)
- [ ] **Faster save/load dialog** (#16): the campaign dialog lists saves
      without scanning them all first; a rejected save is not listed.
- [ ] **Screens the UI smoke does not walk yet**: mission selection,
      salvage, the tutorial, changing a weapon in the mech lab
      (`future-features/UI-SMOKE.md`, slices 3-5).
- [ ] **Stereo panning by ear** (#4): a unit off to the left is heard on the
      left. Nobody has recorded checking it.
- [ ] **In-mission video box position** at resolutions other than 800x600:
      `controlgui.cpp` adds `hiResOffsetX` but not `hiResOffsetY` (remaster
      `51ddcf25`). Check before changing it.
- [ ] **Briefing minimap colours**: the remaster (`3c8dd69e`) says water and
      concrete cells upload with alpha 0, even on stock data. Check by eye
      before porting.
- [ ] **Fog** on actors vs terrain: actors treat "no fog" as 0, terrain as
      0xff (original behaviour, kept). Look for a mismatch at the fog edge,
      ideally on the Pi.
- [ ] **Helicopter dust cloud** (`mech3d.cpp`) draws with the plain matrix,
      unlike the water wake next to it. Check whether it looks wrong.

- [ ] **Selection groups** (branch `spec/selection-groups`), stock and Omnitech,
      any renderer. Every icon shows a 1 at the right end of its strip at the
      start. Select two mechs, Ctrl + 2: their strips change colour and show 2;
      press 1, 2, Shift + 1. Grave goes 1, 2, 1...; Shift + grave goes back.
      Select one mech, Ctrl + grave: it becomes group 3. Let a group's units
      all die: its number and grave leave the selection alone. Save, load,
      press 2. Check that a long pilot name does not run into the digit (it is
      cut short). Grave, Shift + grave and Ctrl + grave say "Group n" / "New
      group: n" in the message lines, stepping through groups changes one line,
      and F1 and the hotkey options list the three commands (key shown as `).

## Path-finding on a worker, VR mesh list (branch `perf/vr-path-worker`)

Only a headset session holds a game step back for the worker, so no desktop check or
CI run covers that.

- [ ] **Quest 2, a mission played to its end, then the next:** units move, order
      changes take effect promptly, radio chatter plays; no crash leaving the mission
      or starting the next, also with the mech bay skipped. Bench runs have not done this.
- [ ] **Same state across runs:** two `-deterministic` headset runs of the same
      mission print the same `[STATEHASH]`, with steps held back. Not yet compared.
- [ ] **Multiplayer on a headset** (`-nethost` or `-netjoin`): a battle plays to its
      result with the worker on.

## VR interface between game steps (#127)

The interface only rests in a headset session, so no desktop run covers it.

- [x] **Quest 2, a mission played** (2026-11-05, fine): the interface updates promptly, health bars,
      timers and flashes run at the right speed (they advance per draw, and were
      probably about 2.4 times too fast before this), and floating help shows
      without ghosting.
- [x] **Pointing at the interface and at the world** stays right.
- [x] **The interface at 1280x960 in a mission** (2026-11-05): judged right on the
      Quest 2, with the size set by hand in `options.cfg`.
- [x] **Every mech drawn at FogPos 75** (`fix-shape-pools`, 2026-11-10): mc2_16 in a
      Quest 2, all five of the lance with their shadows (left-eye capture).
- [ ] **No `TGL pools full` in a long battle:** a big fight late in a mission
      at FogPos 100 in the headset, then check `mc2.log`.
- [x] **Objects in height fog** (`fix-mesh-height-fog`, 2026-11-10): mc2_16 in a
      Quest 2, trees, buildings, mechs and the sky textured, not the fog colour
      (left-eye capture).
- [x] **Sharp interface from launch** (`vr-hud-frame`, 2026-11-10): on a fresh start,
      without taking the headset off, the HUD text is as sharp as it was after a
      headset off and on (judged in a Quest 2).
- [ ] **The pointer with the full-size frame:** it still lands where it aims on the
      panel, on the logistics screens and in a mission.
- [ ] **The same with the default:** the logistics screens and a mission started from
      them, on a headset whose `options.cfg` says nothing or 800x600.
- [x] **Leaving a mission or opening the options screen:** one frame of the old
      interface at most.
- [x] **Panel sized from the layout** (`vr-interface-scale`, 2026-11-11): in a Quest 2,
      the stock menus no longer pixelated, Omnitech's front end and missions as
      before, the pointer and screen changes fine (judged in play, MC2 test and
      Omnitech).
- [x] **Interface panel without sparkle** (`vr-panel-mipmaps`, 2026-11-13): the main menu,
      logistics and the mission HUD, moving the head slowly: no shimmering text or edges (judged
      in play, MC2 test and Omnitech). `MC2_XR_HUD_MIPS=0` in `mc2args.txt` turns it off to compare.
- [ ] **Cost of the panel's mip levels** (PR 151): a `-bench` run with and without
      `MC2_XR_HUD_MIPS=0`, the interface's redraw time on game-step frames.
- [x] **Omnitech's results screens** (2026-11-11): after a Clan Wars mission the
      results' Done button showed and left the screen.

## SDL3 (#219)

The port was built and smoked headless only (Xvfb, `SDL_AUDIODRIVER=dummy`
on CI; WSL's PulseAudio for one run). What a person has to check:

- [ ] **Sound on a real device, GL** (Linux desktop, Windows): menu music,
      weapon and explosion effects, radio voices, a briefing's video sound.
      Same loudness as an SDL2 build? Left/right panning of effects? 8-bit
      effects not buzzy? `mc2.log` says `Opened audio at <rate> Hz ...`.
- [ ] **Fullscreen and windowed** (GL, Windows and Linux): `FullScreen` in
      `options.cfg` on and off, and the in-game toggle; the window centred
      on the right display; resolutions in the options screen match the
      display's modes.
- [ ] **Mouse grab and cursor** (GL): the cursor is hidden over the game,
      held in the window when grabbed, and Alt+Tab gives it back; `-autoexit`
      and `-bench` still hold it at the centre. The scroll wheel zooms, a
      step at a time, on a mouse and on a precision touchpad.
- [ ] **Keyboard**: typing in a text field (pilot name, chat), Shift and
      Ctrl combinations, the grave-key group keys.
- [ ] **High-DPI display** (Windows at 150%, a Wayland desktop): the window
      size. SDL3 gives a content scale where SDL2 gave a physical DPI, so
      the window may open at a different size than with SDL2 on X11.
- [ ] **Pi 4/400, GLES**: on the desktop (Wayland or X11) and on the console
      (KMSDRM); sound through HDMI and the 3.5 mm jack.
- [ ] **Quest APK** (GLES, VR): the game starts in VR, sound plays (AAudio,
      `mc2.log`'s `Opened audio` line), controllers and the screen keyboard
      work, a suspend and resume brings the game back. Phone flavour: touch,
      the on-screen keyboard and the AR camera permission prompt.
- [ ] **macOS** (GL 4.1): the window, sound, Retina scaling.

## STOP message box (#46)

- [ ] **Windows:** a `STOP` (e.g. `-mission nosuchmission`) shows the box
      over the game window and OK ends the game.
- [ ] **Linux under a desktop window manager** (checked so far only under
      Xvfb with no window manager).
- [ ] **Pi console after a `STOP`** on the Pi's own display (KMSDRM): the
      console comes back and the display mode is restored.

## On the Pi 4/400

- [ ] **`-bench` frame match** with the PC runs, **`--scenario`**
      (`bench/mc2_19.fit`, the GLES run with the circling camera has not run
      even in WSL), and **`--perf`** (dwarf mode not tested anywhere). (10-31)
- [ ] **PR #6 hitch numbers**: never measured.
- [ ] **llvmpipe on the Pi** dropped from 50/67 fps to 45/48 and then about
      15 fps; cause never confirmed from `results.csv`. Low priority.
- [ ] **VR Phase 0 stage times** (`-bench`, `<stage>_ms` columns, with and
      without `--fov`): the Pi runs for the go/no-go
      (`future-features/VR-TABLETOP.md`).
- [ ] **Render performance candidates** (`future-features/PI-RENDER-PERF.md`):
      each is measured with `scripts/bench.sh` on the Pi before and after.

## On the Quest (VR, `future-features/VR-TABLETOP.md`)

- [ ] **Omnitech missions with units waiting off the map** (#197). In MC2 Omnitech:
      lasko11, finish the tower, gate and turret objectives and go to evac: the
      enemy Bushwacker comes up from the bottom edge, and once it is dead Evac
      completes even with allied units nearby. lasko10: all four mechs of the group
      at the top edge come in (before, its Atlas and Bushwacker stayed off the map).
      lasko5 plays as before (its truck now drives out from its original start too).
- [ ] **Small units are easy to point at** (branch `formation-aim`). Infantry, power
      armour and light vehicles take the pointer from about as far off as a medium
      mech does (a 7 m sphere at least, from 3 m). Check that ground right beside a
      small unit can still be clicked for a move a little further off, and that a unit
      just behind another can still be picked. The pointer's dot sits on the unit, not
      in the air in front of it.
- [ ] **Drag select follows the hand** (branch `formation-aim`). In a mission, sweep the
      pointer across the ground and pull the trigger as it moves, then drag: the box
      is drawn on the ground from where the pull started and the beam follows the
      hand (before, the beam often stayed on the first point and no box came, or the
      pull did nothing). A quick pull without moving still selects one unit, and a pull
      started over the panel still goes to the panel.

- [ ] **Called shots on the left stick** (branch `formation-aim`). In a mission with a
      mech selected: click the left stick in and hold it, push it up, down, left or
      right: the pointer's dot turns yellow, and pointing at an enemy mech shows "Aim at
      Head / Legs / Left Arm / Right Arm" above its bar; give the attack order on it
      (grip in the default left/right mouse profile, trigger in the one-button one) for
      the aimed attack. The map does not pan while the stick is clicked, nor when it is let
      go still pushed, until it comes back to the centre. Clicked in without a push it
      is force fire (F) as before. The direction holds as the thumb eases off or rolls
      a little round, and does not flicker on a diagonal.

- [ ] **Left stick pans the way you face** (PR #170).
      In a mission, turn your body (or head) to the side and then round, and
      push the left stick ahead each time: the view moves the way you
      look, never sideways or back. Half way between, it pans diagonally,
      and a part push (not to the stop) pans too. On the tabletop the stick
      pans along the table, whichever way you look.
- [ ] **Bomber target marker and explosions** (branch `fix/bomber-marker-explosion`).
      Call a strike, then another close by: while the first marker spins, the
      second's explosion shows whole, with no square in it, and the marker's
      rings look soft rather than black-edged. Checked on the desktop with
      `MC2_VR_PATHS=1`, which never showed the square itself, so only the
      headset can confirm that part.
- [ ] **Game camera's field of view** (PR #86, `future-features/VR-FOV.md`).
      Done on a Quest 2: the log line, world clicks near the horizon and past
      the terrain's edge, the frame rate against `MC2_XR_FOV=0`. Still to see:
      brackets and health bars sit on their units at their usual size;
      a unit drawn past the terrain's edge can be clicked.
- [ ] **Game camera follows the head** (branch `vr-head-camera`,
      `future-features/VR-HEAD-CAMERA.md`). `MC2_XR_PICK_LOG=1` in `mc2args.txt`;
      `MC2_XR_FOLLOW=0` to compare. World clicks at a tilt of about 65 degrees on
      far ground (the log says "screen on", where #86 said off); click behind the
      camera's start after turning round; a click with the head moving is still
      one click, not a drag box, and lands where the beam was; a drag select while
      turning the head; pointing well away from the gaze clicks nothing, and never
      a mirrored spot; with the head still, a pointer on the world is clickable at
      once, and a quick pull while the head turns still clicks. With a level head a
      click never lands under the camera. Clouds, on a mission that has them, do not
      judder or jump with the head. Sticks pan and turn as before whichever way the head looks. Brackets
      and health bars stay on their units through a fast head turn. The minimap's
      wedge turns with the head and stays sane looking up at the sky. Buildings
      behind the start point change state when shot at while you look at them.
      `mc2.log`'s frame rate and `logic_ms` against `MC2_XR_FOLLOW=0` in the mc2_19
      bench, with the head still or `MC2_XR_POSE` set. The system menu changes nothing.
- [ ] **Controllers** (branch `vr-controllers`, Phase 3 progress): in the
      main menu and in a mission, either hand shows a beam, with a dot
      where it meets the interface and no mouse cursor; trigger clicks
      (one click per pull, nothing lost), grip right-clicks, drags on the
      panel work; a trigger pulled off the panel and swept onto it does
      not click; left stick pans the right way, right stick turns the
      right way and zooms (up is in); menu pauses;
      A brings the HUD in front, held A + left stick moves and sizes it
      and logs `MC2_XR_HUD`. The system menu or Guardian releases
      everything (no stuck scroll or button). 2026-11-01: panel clicks,
      sticks, system menu, click hold (side buttons, move orders, drags),
      A and held A all fine; held A moved to the left stick alone
      afterwards (to check). Not tried: grip, menu button, Guardian.
- [x] **Button map** (branch `vr-button-map`; all good on a Quest 2, 2026-11-02,
      double-pulling the trigger included): hold X and click ground: a mech
      runs. Hold Y and click ground: a jump-capable mech jumps. Hold the left
      stick in and click a building or ground: it fires there. Hold B and click
      several points, then let go: waypoints run in order. Right stick click
      selects the units in view. Pushing a stick to pan or turn does not click
      it by accident (a stray right stick click changes the selection).
      Added after that run, still to see: holding B, the left stick pans and the
      lighting stays put; in a text box (a save's name) X, Y and the stick clicks
      type nothing; X does not skip a movie.
- [ ] **Selection groups on the controllers** (branch `spec/selection-groups`):
      right stick click still selects the units in view (now on release);
      double click steps through the groups; held half a second, the
      selection becomes a new group (its icons show the new number); hold X
      and click the right stick: the previous group, and no mech runs. A
      double click that is too slow, or a hold that is too short, should not
      be a common miss: say if 0.3 s and 0.5 s need tuning. Double click
      while pushing the right stick sideways: still the next group (the camera
      pauses for a moment), not the previous one.
- [ ] **Scrolling lists with the right stick** (branch `ui-wheel-scroll`): point at a
      list with a scroll bar (mech lab components, pilots, a briefing's text, the
      encyclopedia, load and save) and push the right stick up and down: a step at
      once, then a steady scroll after a moment, the right way round, and the camera
      does not move. Say if a step (an item, at most a third of the list) or the
      speed needs tuning. The pause menu's options (hot keys) scroll too. In a
      battle, pointing at the panel or the battle, the stick still turns and
      zooms smoothly.
- [ ] **A real fade in the headset**: an enemy mech fading in or out of sight
      looks translucent, without parts drawing badly over each other. Forced
      on the desktop only so far.
- [ ] **Straight ahead, the cases not yet tried** (branch `vr-start-pose`):
      hold the Oculus button to recentre (the log says `moving LOCAL`, and the
      view and HUD follow); take the headset off and on mid-game, also briefly
      while looking to one side (does the world turn under you?); start with
      poor light or position tracking off; put it on with the system menu up
      (it should align behind the menu, and again when the menu closes).
      Launched on the desk and then put on: fine on 2026-11-02.
- [ ] **Pointing at rotated buildings and long walls**: hover names and clicks
      land where the beam points, and a point on a long wall whose centre is
      out of the game camera's view still works. Rotated ones were checked on
      the desktop only, with rays from the game camera.

- [ ] **No hard edges where the world ends** (`vr-round-terrain`). Seen on a
      left-eye capture from an unworn Quest at fog 100 (mc2_19); nobody has looked yet. Look at the horizon and up, on a day mission (`mc2_01`), a night one
      (`mc2_19`), a pure black fog one (`mc2_05`) and Omnitech: no square of ground, no
      line where the sky stops, no black. Does the sky look right when it is level with
      you, and does it stay still as the camera moves and the head turns? Do units in
      the fade read as far away, or vanish too soon (it starts 1216 units from where the
      camera looks, at the Quest's fog setting)? Does the frame rate hold? The window's
      own clear must stay see-through: the HUD has no solid background.

- [ ] **Ground near the eye in VR** (`vr-terrain-near-gap`, PR 145). Looking down, ground
      triangles crossing the eye's near plane were dropped, a pale gap at the bottom of
      the view; the GPU now clips them. Checked only on fixed-pose captures from an
      unworn Quest (mc2_16 at `MC2_XR_POSE=0,-35`, and mission 1's fly-in looking down and
      level, fog 75). Wearing it: look straight down and behind, zoom in and out, and
      watch a fly-in. No gap, no flicker at the bottom of the view, no stretched or torn ground
      near the feet, and water near the camera clips cleanly too.

- [x] **Keyboard for text fields** (branch `quest-keyboard`, PR 181). 2026-11-23, Quest 2:
      "works well". The log shows it shown and hidden twice in the menus, then a LAN game hosted and
      mc2_m02a launched, with no errors.
- [ ] **Keyboard, after review** (PR 181, later commits; not yet in a headset). Fields: the TCP/IP
      address (#179), a mech lab variant name, a save name. The keyboard now sits right next to
      the field (below it in the top half of the screen, above it in the bottom half): is the
      dialog's Cancel button still in view, and does Enter save or confirm the dialog? The Load Game
      dialog opens without the keyboard; clicking its name field brings it up. Open a dialog with a
      field, then close it with the left menu button (Escape): the keyboard goes with it
      (`[KEYBOARD] hidden (its field stopped updating)`). Clicking from one field to another
      keeps it up. In a multiplayer mission, Y + right stick click opens chat (Y alone still jumps),
      the keyboard shows, and Enter sends the message. Open the system menu while typing and come
      back: the keyboard is still there. Known: an overwrite or delete prompt in the save dialog
      hides the keyboard, and clicking the name field afterwards brings it back.

## Omnitech front end on the Quest (`omnitech-frontend-labels-mech`)

Checked on the flat desktop on GL and GLES, and with `MC2_VR_PATHS=1` (the VR
mesh paths on a flat window, which reproduced the solid mech); not on a headset.
Omnitech's menus run at 1280x1024, so try this with PR 96's frame size change in.

- [ ] **Mech view, Omnitech data:** mech bay, mech purchase and pilot ready (click
      a force slot with no pilot) show the mech textured, not a solid colour, and
      inside its frame, turning in place. The mech lab's component view too.
- [ ] **Mech view, stock data:** the same screens. The solid mech came from the VR
      path, not from Omnitech's data, so stock had it too.
- [ ] **Labels, Omnitech data:** no `undefined_string_sebi` on the mech bay, mech
      lab or pilot ready.
- [ ] **Pilot ready, Omnitech data:** the mission's map where the white box was,
      and the mech view fully covering the map and the pilot's panel when a slot
      with no pilot is clicked; click a pilot and the map is back.
- [ ] **A mission still looks right** after the menus: mechs textured and head
      tracked, as the world's meshes stay on the GPU path. In a mission, the
      gameplay options' mech preview is textured and in its frame too, and the
      world is unharmed on going back: no walk opens that tab in a mission.
## Quest playtest fixes (`quest-playtest-fixes`)

- [ ] **Video sound on the Quest:** a briefing video with its own sound
      (`node_*`, `cinema*`) is heard, and a skipped video's sound stops.
- [ ] **The buzz:** a steady buzz at about 1 Hz started late in long sessions on
      SDL's OpenSL driver and carried on into the menus; it was not in the
      game's mix. Android now prefers AAudio, and one session of about 31 minutes
      on it was clean. Play longer sessions, stock and Omnitech, and listen for it.
      `SDL_AUDIODRIVER=openslES` in `mc2args.txt` goes back to OpenSL to
      compare.
- [ ] **KIA box on Omnitech:** lose a pilot and open the pilot review; the box
      shows the pilot's face and an empty dead-picture box, not a second face. No
      UI walk reaches this box, so it has only been built.
- [ ] **Mechlopedia on Omnitech, by hand:** clicks land where they should now it
      is centred: its tabs, list rows, scroll bars and Close. Also salvage and pilot
      review after a mission, then back to mission selection at full size. UI walks
      press buttons by id, not by position.
- [ ] **HUD size on Omnitech:** play several missions in a row; the HUD stays
      full size and does not go small to the lower left. The fix follows a real
      change of frame size, logged as `[XR] the window's frame is now`; a menu
      mode change to 1280x1024 is what shrank it. Its first commit blames taking
      the headset off and on, which the log did not bear out.
- [ ] **Mech lab drags on the Quest:** drag 1x1 and 2x2 components out of the
      diagram and from the list; drag with the other hand's trigger brushed.
- [ ] **Saving with no keyboard** (Quest, and a phone's tabletop): a new save and
      a new variant, from Save and from leaving the mech lab, start with an unused
      name, OK works, and the save loads.
- [ ] **Flat mech lab:** drag a component by mouse from its edge, and flick it
      within the diagram; it should still pick up what was pressed. A flick that
      leaves the diagram before the drag counts picks up nothing, and a component
      that cannot be removed sounds its refusal once.

## Phones and tablets (`future-features/MOBILE.md`, branch `android-flat`)

GLES. Build with `MC2_ANDROID_FLAVOUR=phone scripts/android/build.sh`, install and
push the data as in `android/README.md`, "Phones and tablets".

- [ ] **It starts and fills the screen** on an Android tablet or phone (Android 10 or
      later): no status or navigation bar, nothing left black by a camera cutout.
      The menus are 4:3 in the middle with black bars; a mission fills the screen
      unstretched (round things round). Note the device, its GPU and the screen size.
      Done on a Pixel 9 (Mali-G715, 2424x1080), 2026-11-15.
- [ ] **A mouse plays mc2_01** (phase 0's exit): a Bluetooth or USB mouse and keyboard
      through the campaign start, logistics and the mission to its end. Clicks land
      where the cursor is drawn, across the whole screen.
- [ ] **Menus and logistics by finger** (phase 1): taps click where the finger is, a
      double tap selects all of a type, a held or moved finger drags (mech bay, pilot
      screens). No click should come from landing two fingers. Is the 80 ms wait before
      a held finger presses noticeable?
- [ ] **Camera by two fingers** in mc2_01: pinch out zooms in, pinch in zooms out, one
      zoom level per quarter of spacing; moving both fingers scrolls the map with them
      (not against them). Are the slop (2% of the screen height) and the scroll dead
      zone (6%) right on a phone and on a tablet?
- [ ] **A mission by touch** (phase 2) in mc2_01: tap a mech to select it, tap ground
      to move, tap an enemy to attack (the one-button profile while touching). The
      command bar shows on the right edge only in the mission, not in menus or the
      pause menu. Waypoints: tap it, tap several points, tap it off: the mech walks the
      route. Add: tap it, tap two mechs: both selected. Force fire: tap it, tap ground:
      they fire at it, and the button goes out. Visible, Group and New grp do as E,
      grave and Ctrl + grave. Does the bar cover anything that matters (radar, the
      top right messages)? Are the buttons big enough on a phone?
- [ ] **Long press** in mc2_01: hold a finger still on one of your mechs for half a
      second: the camera follows it. Hold on empty ground, then drag: the camera turns
      and tilts. Is half a second right? In a menu, holding a list's scroll arrow still
      scrolls.
- [ ] **On-screen keyboard:** tap the pilot name field (prefs) and a save game name:
      Android's keyboard comes up, letters, digits, backspace and Enter type into the
      field, and it goes away when the field loses focus. Is the field hidden under
      the keyboard on a phone (it goes over the game, adjustNothing)? Cancel the save
      dialog with the keyboard up: does the keyboard go too? Hide it with Back, then
      tap the field: it comes back.
- [ ] **No edge scroll from a tap:** in mc2_01, tap a control panel button at the bottom
      edge and lift; the map must not keep scrolling. Then use a mouse: edge scrolling
      works again.
- [ ] **Split screen or a foldable** (Android): change the app's size while it runs; the
      picture fills the new size and taps still land under the finger.
- [ ] **A touch screen laptop** (Windows or Linux, GL): taps and the two finger
      camera work, and moving or clicking the mouse afterwards gives the cursor back
      to it. On Linux under X11, check that a tap clicks once, not twice (X's own
      touch-to-pointer emulation).
- [ ] **Switching away and back** mid-mission (phase 3): press Home, open another
      app, come back. The mission is paused with the pause menu up and has not run on;
      the sound stops while away and comes back. Does the picture come back with its
      textures? If the GL context was lost, the game quits with an `[APP] FATAL` line
      in `mc2.log` instead. Note the GPU (Adreno, Mali, PowerVR); try two vendors.
- [ ] **A phone call or the screen turning off** mid-mission: the same as switching
      away. In a menu nothing pauses, and the menu is as it was.
- [ ] **The resume save** (phase 3): in a campaign mission, give a few orders, go to
      Home, then close the app from the recent apps list. Start it again: it goes
      straight into the mission, paused, with the units where they were, and the
      campaign carries on after it (results, then logistics with the same mechs and
      pilots). Then switch away and back without closing: the next start is the
      main menu, not the old mission. How long does the save take when switching
      away (`[RESUME] saved` in `mc2.log`)? The pause menu slides in at the right
      edge with its buttons (it once came up as a black panel: fixed, checked on a
      Pixel 9 with `-suspendexit`).
- [ ] **A restored mission's look** (2026-12-22): save and load in `mc2_03` from the
      pause menu, on a phone or the headset. The valley fog and the shadows baked
      into the ground are there after the load as before it, and the load does not
      leave a long stall.
- [ ] **Exit and start again:** Exit Game from the main menu, then open the app at
      once from the launcher. It starts normally; `mc2.log`'s previous run ends with
      `[APP] main ended: closing the process` and no `CRASH` lines.
- [ ] **Switching away at a mission's end:** go to Home while the mission-won
      sequence or an in-mission movie plays. Does the pause menu come up over it on
      return, and does closing it carry the end of the mission on as normal?
- [ ] **The Quest now pauses too:** on a Quest, take the headset off mid-mission until
      it sleeps, then put it back on: the mission is paused with its pause menu
      (new with phase 3), which the controllers close. Is that wanted in VR?
- [ ] **A data update over adb-pushed data:** with the data pushed by `adb` and little
      space left, install a full APK: it installs (only new or bigger files count
      against the space), and files the new data no longer has are removed
      (`[DATA] removed` lines in `mc2.log`).
- [ ] **The full APK on a fresh device** (phase 3's exit): build with
      `MC2_ANDROID_DATA`, install it on a device that has never had the game data
      pushed, start it: toasts count the install up (how long does it take?), then
      the main menu, with no first-start exit (the old sniffer). Start it again: no
      second install. Install an APK with changed data over it: it copies again, and
      the settings and saves are still there.
- [ ] **Not enough space for the data:** fill the device until less than the data's
      size is free and start a fresh full APK: a message box says how much is needed,
      and the app closes.
- [ ] **Beside the Quest app:** on a Quest, the phone APK installs next to the VR one
      and runs as a flat window in the headset's home.

## AR tabletop (`future-features/AR-TABLETOP.md`, branch `ar-tabletop`)

Quest: the Quest build with `MC2_XR_TABLE=1 -mission mc2_01` in `mc2args.txt`.

- [x] **The battle stands on the table**, the room round it through passthrough,
      and walking round it or leaning in moves the view. Done on a Quest 2,
      2026-11-16 (after the head position fix: it was on the ceiling).
- [ ] **The interface panel reads easily**: above the table (20 degrees over the
      horizon, 1.5 m away, 1.6 m wide) with no need to cross the eyes. Hold A
      and push the left stick to move it; the log prints the `MC2_XR_HUD` value
      to keep. Placed by hand at 17 degrees and 1.54 m on a Quest 2, 2026-11-16,
      where the old limit stopped it; the new default is not yet seen.
- [x] **Clicks on the table** select and order units where the pointer meets the
      ground (the ray is in the table's frame). Done on a Quest 2, 2026-11-16.
- [x] **A puts the table at the right controller**, laid on a real table, the
      right stick zooms it (the log prints `MC2_TABLE_SCALE`), and the left
      stick scrolls the map across it. Done on a Quest 2, 2026-11-16 (mc2_05,
      zoomed between 1:285 and 1:1673).
- [ ] **Normal VR (no `MC2_XR_TABLE`)** still feels right: leaning and rising
      moved the eye the wrong way before the fix, by centimetres.
- [x] **A drag box on the ground** (Quest, in normal VR and on the table):
      drag the trigger across some units; the box lies on the terrain round
      them, a white edge and a faint fill, in both eyes, not on the interface
      panel, and the units inside it are selected. Done on a Quest 2 on the
      table, 2026-11-21 (mc2_21): the corner follows the pointer. Normal VR
      not yet seen with the fix.
- [ ] **Model views on the tabletop**: with the tabletop on, the mission
      briefing's mech and objective views and the mech lab's mech turn as
      usual, seen from the side, not from straight above.
- [x] **"Tabletop view" in the graphics options** (Quest only, under the
      hardware rasterizer box): tick it, Accept, and the battle goes onto a
      table ahead of you with the room round it (`[XR] tabletop on`); untick
      it and the battle is all round again, with the haze back where the fog
      setting puts it (`[XR] tabletop off`). Both in a mission and from the
      main menu; it is still set after a restart (`VRTabletop` in the
      options file). Cancel puts the old setting back. With no saved setting
      `MC2_XR_TABLE=1` still starts it on. Not on desktop or the phone.
      Done on a Quest 2, 2026-11-20: off and on again in mc2_23, the table
      back ahead at the zoom set before (1:391), saved as `VRTabletop`, no
      errors in `mc2.log`.

Phone: the phone build (`MC2_ANDROID_FLAVOUR=phone`) with `MC2_AR_TABLE=1` in
`mc2args.txt`, on a phone with ARCore (Pixel 9). GLES.

- [x] **The camera asks and ARCore starts**: the permission prompt on the
      first start, then the camera image fills the screen behind the game;
      `[AR] tracking` in `mc2.log`. Done on a Pixel 9, 2026-11-16. Still to
      see: turning the phone over (the other landscape way) keeps the image
      upright and unstretched.
- [x] **The battle stands on the table**: pointed at a table and moved a
      little, `[AR] table placed on a surface` and the battle on it, staying
      put as the phone walks round it and leans in, at a sensible size. Done
      on a Pixel 9, 2026-11-16 (mc2_01 on a desk; at first all haze, fixed).
- [x] **Taps on the table** select and order units where the finger is; taps
      on the interface work as in a flat game. Two fingers scroll the map.
      Done on a Pixel 9, 2026-11-16.
- [ ] **A drag box on the table**: drag one finger across some units; the box
      follows the finger without jumping, and selects the units inside where
      the finger lifted. (It jumped and ended in the wrong place before the
      fix that keeps the pointer put while a point waits.) The box lies on
      the ground of the battle, a white edge and a faint fill, and the units
      selected are the ones inside it.
- [ ] **The table stays put after placement**: once `[AR] table placed`
      is logged, ARCore stops looking for surfaces; walk round the table and
      come back: the battle has not drifted off the desk.
- [ ] **Units near the table's edge**: tap a unit at the edge nearest the
      phone, and ground there: it selects and orders, the panel is not
      pressed. The same on a Quest 2 by pointing (it could not pick there:
      the game camera now keeps the table off the interface on its screen,
      `vr_eye::clearRadius`). `MC2_XR_PICK_LOG=1` logs the clear radius.
- [ ] **Switching away and back** (Home, then the app): the camera comes back
      and the battle is where it was.
- [ ] **Without `MC2_AR_TABLE`** the phone plays flat as before (no camera
      prompt).

## On a Mac (`future-features/MACOS.md`, branch `macos-port`)

- [ ] **A mission on an M-series Mac** (GL, macOS GL 4.1). Homebrew `sdl2 sdl2_mixer sdl2_ttf glew
      ninja cmake`, then the Linux desktop GL build commands with
      `-DCMAKE_PREFIX_PATH="$(brew --prefix)"`; game data built on any machine and copied over.
      `./mc2 -mission mc2_01 -autoexit 3000` from the game directory: it should reach `[AUTOEXIT]`
      with no `OpenGL Error` or shader compile errors in the output, and the fog and mech lighting
      should look as on Linux (they come from the `SceneData` block that macOS binds by name).
      Then a few minutes played by hand: mouse, right click (two-finger tap), keyboard, sound.
      Note the macOS version and the chip.
      First run 2026-11-23 (issue #183: M2, macOS 15.5, `4.1 Metal - 89.4`): the mission ran, but
      the lit-texture shader failed to link and the game exited with status 133; both fixed in
      #184, which CI now checks on Apple's software GL. Still to do on a Mac: rerun after #184 for a
      clean exit and no shader errors, look at the 3D models (they had no shader in that run), the
      by-hand checks above, and `MC2_VSYNC=0 ... -bench` for a frame rate (the 59.4 fps was vsync).
      Second run (issue #185, after #184, played by hand): keyboard fine, but the mouse reached only
      the top-left quarter and clicks landed there, on the Retina display. Fixed in the PR for #185
      (mouse points to drawable pixels). To check: the cursor reaches every edge and clicks act
      where it is, on the built-in Retina screen and on a non-Retina external one, after resizing
      the window, and with Universal Control off; the log's `window:` line should show 2x on Retina.

## Releases (`RELEASES.md`)

- [ ] **Windows full zip** (`release-full`). On a Windows PC with nothing
      extra installed: unzip the `-full` zip, double-click `mc2.exe`, no first
      run exit, the main menu and a mission work. GL. CI cannot run this one.
- [ ] **Full package on a Pi 400** (`release-full`). Unpack, the `apt` line,
      `./mc2`: the settings suit the Pi. CI runs it only under llvmpipe. GLES.
- [ ] **Quest APK from CI** (`release-apk`). Follow `dist/INSTALL.md` with the
      release's APK and shaders on a Quest 2: the app starts in VR, a mission
      loads, and `mc2.log` has a `[LOG] MechCommander 2 <version>` line naming the
      release. GLES.
- [ ] **Player log on Windows and the Quest** (`log-file`): double-click
      `mc2.exe`: `mc2.log` appears in the game folder (or the config folder if
      `HOME` is set), the console still shows the output, and a second start
      keeps `mc2.previous.log`. A crash on either adds `CRASH:` lines to the
      log. Linux was checked under Xvfb only.
- [ ] **A package on a clean machine** (phase 1 exit): unpack the Linux x64
      package on a machine that has never built the game, install the apt
      line from `INSTALL.md`, build the data with `./build_gamedata.sh`,
      start a mission.
- [ ] **The Windows zip** on a Windows PC without Visual Studio: it starts
      (the C++ runtime and DLLs are next to `mc2.exe`), with data copied
      from a Linux build.
- [ ] **The Pi package on Raspberry Pi OS 64-bit**: the apt line is enough,
      and what the first start writes to `options.cfg` (RELEASES.md: ship a
      low-detail template if it picks too high).

- [ ] **Phase 5, `v0.2.0-rc1`**: run by hand on Windows, Linux x64 and a
      Pi 400.
- [ ] **Phase 6, `v0.2.0`**: Pi hardware results in the release notes.

## MC2X (`future-features/MC2X-COMPAT.md`)

Built from MC2X's one-line help texts and checked by unit tests and headless
smoke runs (plus a few screenshots); nobody has used them in play. Needs a
game folder from `scripts/mc2x_import.py` (the player's own downloads) and a
window of at least 1280 wide: MC2X's layouts start at 1024 and put some
buttons off the screen there. Run on **GL**; the same on **GLES** and in the
Quest's MC2X app (`com.nicholasthorn.mc2.mc2x`) where noted.

- [ ] **A REAP3 mission from the menus:** main menu, the operation map with
      all 24 missions and their pictures, briefing, mech bay, launch; MC2X's
      own art on every screen, no stock screen showing through.
- [ ] **Formations:** select three or more units, open the Formation button's
      palette, pick line, wedge, column and circle in turn and order a move
      each time. The group ends in that shape round the point clicked, facing
      the way it moved, and the indicator shows the formation chosen. "None"
      moves as stock does.
- [ ] **Support units, both tabs:** call in a drone, the kamikaze swarm (five
      arrive), a humvee, the infantry carrier and one unit from the second
      tab. Each is charged its listed price in resource points, comes in by
      VTOL and takes orders. A mission that switches a unit off
      (`<x>EnabledDefault`) shows its button greyed.
- [ ] **C-Bills and the spy map:** Button22 turns 10,000 C-Bills into
      resource points, Button23 all resource points back; the spy map
      (1,000,000 C-Bills) shows every unit on the tac map for 60 seconds,
      then goes back to what the sensors see. Each button greys out when it
      cannot be afforded.
- [ ] **Dropship fire:** select a spheroid dropship, press its fire button and
      click the ground: it fires at that point.
- [ ] **Hide ID:** hide a unit and walk it near an enemy: the enemy does not
      react until the unit fires or is un-hidden.
- [ ] **Pick-up and drop-off:** a Transport or Lander picks up a friendly mech
      and puts it down elsewhere, on open ground even when the transport
      hovers over water or a cliff. A transport destroyed with cargo puts the
      cargo down where it fell. Save with cargo aboard, load: the cargo is on
      the ground.
- [ ] **Recharge and reload:** a supply carrier in recharge mode next to a
      repair vehicle refills its refit points; in reload mode, the
      ammunition of units within reach. Unit tested only so far.
- [ ] **Exit unit:** the pilot ejects unhurt and the unit stands empty; the
      salvage craft can give it a pilot again.
- [ ] **The same mission on the Quest** (MC2X app, controllers only): the
      formation palette, both support tabs and the unit buttons can be
      reached and clicked on the panel.

## One Quest app: MODS (`future-features/QUEST-ONE-APP.md`, PR #224)

Scripted on the Quest 2 on 2026-12-13 (in the PR): Omnitech and MC2X play
from `mods/` with `-mod`, `options.cfg`'s `ActiveMod` chooses the game, and
the MODS walk lists the games and asks to start again. A walk never starts
again, so these need a person in the headset:

- [x] **Pick and restart** (2026-12-13, Quest 2, by hand in VR, the test
      APK of this branch with SDL3 from PR #219 merged in, `4e9b4712`):
      start menu, MODS, pick MechCommander Omnitech, PLAY. The app closed
      and came back by itself in Omnitech about 20 s later, with no tap
      (`RestartActivity`). `mc2.previous.log` has `[MODS] restart into
      omnitech` and `[MODS] restarting`, `mc2.log` `[mod] active: omnitech`;
      Omnitech's a_0_3 was then played to a loss and, again, a win.
- [ ] **Back to stock and to MC2X** the same way; each starts in its own
      game, and the choice stays after the app is closed and opened again.
- [ ] **Omnitech saves:** Load Game in Omnitech lists the saves copied from
      the old `.mco` app, and one loads. Saving under a new name works;
      saving over a copied one fails until PR #209 is in (adb owns them).
- [ ] **A launch choice locks the list:** with `-mod omnitech` in
      `mc2args.txt`, MODS shows the note once another game is picked, and PLAY
      is off; Omnitech's own campaigns still start.
- [ ] **MODS with campaigns** (`OPTIONS-AND-PICKER.md`, PR #301): on the Quest
      with a controller, on a phone with a finger and on Windows with a mouse,
      from stock pick Omnitech, then one of its campaigns, PLAY. The app comes
      back by itself in that campaign, without the intro or the menu, and after
      it is closed and opened again it starts at Omnitech's menu. The list
      opens without a long wait, and its lines are easy to hit. Cancel, and a
      campaign of the running game, which starts at once, work too.
- [ ] **MODS and the resume save, Quest:** leave Omnitech in a campaign mission
      with the Meta button and close it, start stock from `options.cfg` (or
      pick it, if the mission resumes first), then pick an Omnitech campaign:
      that campaign starts, not the old mission.

## The ImGui overlay (`REMASTER-ALIGNMENT.md` item 17)

Seen on Mesa's software renderer only (desktop GL and GLES, a scripted
mouse). `MC2_OVERLAY_TEST=1` (on the Quest, a line in `mc2args.txt`) opens
its test screen at the start: a button, a box, a slider, a list and Close.

- [ ] **Quest:** the screen is on the interface panel, its text sharp and
      easy to read, not squashed. The controller's pointer lands where it
      points; the trigger presses, drags the slider and the list's scroll
      bar; the stick scrolls the list. After Close the menu works as before.
- [ ] **Phone:** a finger presses and drags the same; the screen sits inside
      the menus' 4:3 picture, not over its bars.
- [ ] **Pi 4:** it draws, and the menu under it is undamaged.
- [ ] **GAME RULES, on each of them:** Options, Gameplay, GAME RULES. Press a
      value, drag a slider on each tab (the weapon ranges are the narrowest),
      read a rule's help by pointing at it, then OK and ACCEPT; opened again,
      it shows what was set.
- [ ] **MORE OPTIONS, on each of them:** Options, Graphics, MORE OPTIONS (left
      of DEFAULT, its text inside the button). In a mission, the two camera
      speeds at 50% and 300% are felt after ACCEPT, and the view distance is
      seen. A phone shows vertical sync too; the Quest those three and
      Tabletop view, which switches at ACCEPT as its old check box did.
- [ ] **Omnitech's Graphics tab on the Quest:** nothing drawn over FORCE
      RESOLUTION any more (Tabletop view was), or over its two-line warning.
- [ ] **MORE OPTIONS, a desktop with a display** (Windows, Linux, Pi): Full
      screen and back, at once on ACCEPT, the pointer still landing where it
      points and the window fully drawn; vertical sync off and on without a
      restart (the frame rate passes the display's when off). With two
      monitors: Monitor is listed with both names, and after a restart the
      game opens on the one chosen.

## Directed cuts in the headset (PR #290)

- [ ] **sm_03 with its four cuts** (GLES, Quest 3; installed 2026-12-16 in `com.nicholasthorn.mc2`,
      Omnitech mod). Load the save made after sm_02. The briefing film on the mission screen, then in
      play: the intro, the first sight of the enemy (walk at the Falcons: the usual route meets nobody)
      and the Kwaidan's lift-off at the landing area. Is each held picture comfortable, is the sky whole,
      does the ship rise smoothly with dust under her, and does the debrief follow the black ending?
      (2026-12-16: comfortable to watch; the live contact cut took the hands off the fight, and the
      tabletop's cuts were far too small. Both changed, below.)
- [ ] **sm_03 again, from the tabletop too** (GLES, Quest; build of 2026-12-17). On the table: does a
      cut come up full size, straight ahead, and the table come back where it was? Passthrough too.
      At first contact: does everything stand still for about 3 s, are the quick fades comfortable,
      and do the controls answer as soon as the battle is back?

## KTX2 textures (`future-features/KTX2-GLTF.md`, item 18)

Run on Mesa's software renderer only, GL and GLES, with files made by a
script. The formats the Pi and the Quest take come from other people's dumps.

- [ ] **Pi 4 and Quest, GLES:** put any `.ktx2` in a mod, start a mission and
      read the `[KTX2] the driver takes ...` line in `mc2.log`. Expected:
      ETC2 and ASTC on both, no BC7. Correct the table in the spec.
- [ ] **An ASTC file on each:** a building or tree cooked with the command in
      `MOD-TEXTURES.md`. It draws as the TGA does, without shimmer at a
      distance, also in VR. This is the first test of that command.
- [ ] **A BC7 file on each:** it is decoded; loading is not noticeably longer.
- [ ] **Windows, a real GPU, GL:** a mission with a BC7 mod against the same
      with `MC2_KTX2_DECODE=1`. They should look the same.

### Basis Universal (ETC1S and UASTC)

Run on Mesa's software renderer only (GL: BC7; GLES: ASTC 4x4, and ETC2 with
`MC2_BASIS_TARGET=etc2`), with a building's texture made with the `basisu`
commands in `MOD-TEXTURES.md`. Make one ETC1S and one UASTC file of the same
picture, and put each in a scratch mod in turn.

- [ ] **Quest, ASTC:** `mc2.log` says `[KTX2] Basis Universal files are
      transcoded to ASTC 4x4`. The building draws as its TGA does, in the
      tabletop and the full-size view, without shimmer at a distance. Note how
      much longer a mission with a few dozen such files takes to load.
- [ ] **Pi 4, ETC2:** the log says `transcoded to ETC2` (or ASTC 4x4, if this
      Mesa has ASTC: then also run once with `MC2_BASIS_TARGET=etc2`). The
      building draws as its TGA does. Note the load time, as above: the Pi's
      CPU does the transcoding.
- [ ] **Windows, a real GPU, GL:** the log says `transcoded to BC7`; the same
      mod with `MC2_BASIS_TARGET=rgba8` looks the same.

## glTF static props (`MOD-MODELS.md`, item 18)

Run on Mesa's software renderer only, GL and GLES, with a model made by a
script (a box), never a real one exported from Blender.

- [ ] **A model from Blender:** export a building as `.glb` with "+Y Up" and
      list it with `"upAxis": "y"`: it stands upright, faces the way the
      stock one does, and is not inside out. Then a box from the remaster's
      how-to script, without `upAxis`: upright as well.
- [ ] **Quest, tabletop and full-size VR:** the model in both eyes, in its
      place, its shadow on the ground, highlighted when the cursor is on the
      stock building's spot, fogged at a distance; destroyed, it changes to
      the wreck (or the stock wreck).
- [ ] **Pi 4:** a mission with a few hundred props replaced by models of
      2,000 triangles: the frame time against the same mission without.
- [ ] **Night mission:** a model with the stock marker colours in `COLOR_0`
      lights them at night as the stock building does.

## The 30 Hz tick, step 1 (`future-features/SIM-TICK.md`, item 15)

In VR the mission's simulation now runs in fixed 1/30 s ticks inside each
30 Hz game step (0, 1 or 2 a step); flat play is unchanged. Run on a desktop
only, headless, with `-deterministic` and `-bench`.

- [ ] **Quest bench against today's** (GLES): `scripts/android/run_bench.sh`
      on mc2_01 with this build and with the one before it. Frame rate and
      step frames (`logic_ms`) about the same; the CSV's new `ticks` column
      adds up to about 30 a second (5 ticks every 12 headset frames at 72 Hz).
- [ ] **A click and a held key in VR**: order a lance with the ray and a
      click, and scroll the camera with a held key or stick: each happens
      once, as before, not once per tick.
- [ ] **Mission time in VR**: a mission with an ABL timer or a timed
      objective, and a directed cut's held time: each runs as long as before,
      on the wall clock.
- [ ] **Path worker in VR**: a big battle (mc2_19's bench scenario) with
      the worker on (its default): units find their paths, no hitch at each
      order; with `MC2_PATH_WORKER=0` the same.

## The 30 Hz tick, step 2: game speed (`future-features/SIM-TICK.md`, item 15)

Run headless only: `-deterministic` at 0.25x, 1x and 2x, the UI walks and
the multiplayer battle. Nobody has seen the button or pressed the keys.

- [ ] **The button on a desktop** (desktop GL, 1920x1080 and 800x600): in a
      mission with nothing selected, the minelayer's square shows "1x" on an
      empty frame; a click goes 2x, 4x, 0.5x, 1x with a "Game speed" line
      each time, a right-click goes back; at 2x and 4x units and shots move
      faster, the music and voices do not; at 0.5x slower. Select a
      minelayer: its button takes the square; select a mech: the speed
      button is back.
- [ ] **The keys**: `]` and `[` step 0.25x to 4x and stop at the ends; F1
      lists them as Faster and Slower Game Speed; the hotkey options can
      rebind them.
- [ ] **Multiplayer**: the button is greyed at 1x, and a click or a key says
      "Always 1x in multiplayer."
- [ ] **The Quest**: the button by ray and trigger, at the bar's size, as
      above; 4x in a big battle (mc2_19) keeps the headset frame rate (ticks
      past 8 ms of a step wait for later steps, so the game may run slower
      than 4x rather than drop frames).
- [ ] **A Pi** (GLES): a big battle at 1x and at 4x; at 4x the game may run
      below 4x where frames are slow, but the frame rate holds.
- [ ] **A phone**: the button by touch.
- [ ] **Frames with no tick (step 3a)** on a desktop at 60 Hz or more: at
      0.5x and 0.25x, units, trees, buildings, shots and craters never
      flicker, and scrolling or zooming the camera moves them, their bars
      and select boxes smoothly; the units themselves move in steps until
      step 3b. On the Quest (VR runs the tick at 1x): nothing flickers in a
      big battle, against today's APK.
- [ ] **Drawing between ticks (step 3b)** on a 60 Hz and a 144 Hz desktop,
      flat play at 1x: units walk, turn and jump as smoothly as before the
      tick (their legs and torsos step at 30 Hz), shadows stay under them,
      bars stay over them; at 0.25x they glide. A mod model (MC2X) moves
      with its unit.
- [ ] **VR every frame (step 3c)** on the Quest, against step 2's APK:
      `scripts/android/run_bench.sh` mono and stereo, the frame rate and
      the median frame (every headset frame now runs the frame part and
      draws the units between ticks, where frames between 30 Hz steps only
      redrew); units walk smoothly in the headset at 1x and glide at
      0.25x; a trigger click and a held key (B for Ctrl) work on the map
      and on the interface panel; the panel's hover and menus respond, also
      with the mission paused; the speed button by ray.
- [ ] **The rest between ticks (step 4)** on a 60 Hz or faster display
      (GL) and in the headset, at 1x and 0.25x: legs, arms and torsos
      move without 30 Hz steps (a mech turning its torso, a walk cycle at
      0.25x); a tank's turret turns smoothly; shots in flight (PPC,
      autocannon, missiles) travel smoothly and still start at the gun
      and end at the hit; with the camera following a unit (double-click
      its icon), the unit stays still on screen and the ground slides
      smoothly, with no shake; a unit that jumps or dies is drawn right.
      On the Quest, the frame time against step 3c's APK (every node now
      blends each frame).
- [ ] **Nothing flickers between ticks** in the headset, at 1x, with the
      user's options of 2026-12-19 (all the graphics options on): trees
      keep one brightness (fixed: a replayed transform now keeps the sun
      off for a tree); an enemy mech of a type the player's lance also has
      (sm_03 from the Strikers campaign: the Falcon Vultures, in the
      opening cut's last shot and in battle) stays drawn (fixed: a replayed
      transform now keeps the mech's own paint); the compass (backslash) is
      steady, which no capture has shown yet. To catch a flicker in frames:
      `MC2_XR_SHOT=1500 MC2_XR_SHOT_COUNT=24` in `mc2args.txt` saves both
      eyes on 24 frames in a row, and `MC2_XR_SHOT_CUT=720,30` does it that
      many eye frames into each cut.

## Crash bundle (`future-features/CRASH-BUNDLE.md`, item 19)

Run under Xvfb on Linux only: a clean end, `kill -9` and `kill -SEGV`.

- [ ] **Windows, a crash:** a crash in `mc2.exe` (a debugger's "break and
      crash", or a test build with a null write) leaves
      `crashes/<start>-crash.dmp` beside `mc2.log`, and it opens in Visual
      Studio or WinDbg with the stack at the fault. The next start keeps
      `crashes/<start>-crash.log` and its log has the `[CRASH]` line.
- [ ] **Quest, closed from the system menu** while in the game: the next
      start keeps nothing (the system closed it in the background), and no
      `[CRASH]` line.
- [ ] **Quest, a run that dies in play** (a crash): the next start keeps it
      in `crashes/` in the files folder, and `adb pull` gets it. Note also
      what a power-off mid-game leaves: kept as `killed`, or taken as closed
      in the background.

## Alpha strike (`future-features/ALPHA-STRIKE.md`)

- [ ] Desktop, a display: select a lance in mc2_01, point at an enemy and
      press **Q**: every mech fires all its weapons at once, with the attack
      sound; Q again at once does nothing (too hot, or the weapons still
      marked), and works again some 20 s later. Q with nothing selected,
      nothing targeted or a unit of ours under the cursor gives the
      "invalid" sound and orders nothing.
- [ ] The keyboard reference (F1 in a mission) and the Options hotkey list
      show "Alpha Strike" on Q, and it can be rebound.
- [ ] GAME RULES, Advanced: "Heat generated" at 0% lets Q fire every few
      seconds; at 200% a mech can alpha half as often.
- [ ] Two machines over the network: a client's Q fires on the host too.
- [ ] Quest: no button gives Q yet (left for the controller map); nothing
      else changed.

## Weapon supply (`future-features/WEAPON-SUPPLY.md`)

- [ ] Desktop, a display: a new campaign with GAME RULES "Weapon supply"
      at Limited (1). In the mech lab, add two of one weapon to a mech:
      the second gives "Weapon supply exhausted" and is not added. Accept.
- [ ] Take that weapon off a second mech and accept: it is now a spare, and
      a third mech can be given one again.
- [ ] A mech carrying a weapon the campaign does not sell yet (an Omnitech
      or late-campaign variant): take it off without the "unavailable
      technology" warning, accept, and it shows in the component list and
      can go on another mech; a second copy cannot.
- [ ] Save, quit, load: the same weapons are still spare or used up. Play
      a mission: afterwards each weapon can be bought once again.
- [ ] Unlimited (the default): the mech lab works as before, and a stock
      campaign save has no `[WeaponSupply]` block.

## Baked ground shadows and AO (`future-features/GRAPHICS-TERRAIN.md`, PR 2)

- [ ] Pi 4/400, GLES: the `[GROUNDBAKE] <mission> <ms>` line in the log for
      mc2_01, mc2_03, mc2_17 and mc2_19. Over 2000 ms on a stock map means
      the cache or a worker thread is needed.
- [ ] Quest 2, mc2_03 and mc2_01, both eyes: building and tree shadows sit
      under their objects in each eye (the unprojection is set per eye), and
      do not swim when the head turns.
- [ ] Quest 2 and Pi: frame time of `-bench` mc2_19 before and after; with
      the bake on, static objects draw no projected shadow, so it should not
      rise.
- [ ] Desktop, a display: Shadows off in the options hides the baked
      shadows too, at once; a building destroyed in mc2_01 loses its baked
      shadow within a second.
- [ ] Desktop: buildings drawn with an HD model keep the runtime shadow and
      get no baked one twice over.

## Sky dome (`future-features/GRAPHICS-TERRAIN.md`, PR 3)

- [ ] Quest 2, mc2_01 and mc2_19, `SkyDome` on (it is off on GLES by
      default): look straight up and straight down past the ring. No black;
      the colour above the ring meets its top edge without a visible step,
      and the night sky is dark blue. Note the frame time before and after
      (one extra full-screen fill of flat colour per eye).
- [ ] Quest 2: a staged cut with a low camera shows the sky above the ring.
- [ ] Quest 2, tabletop: no dome (the room is the sky).

## Valley fog (`future-features/GRAPHICS-TERRAIN.md`, PR 4)

- [ ] Desktop, mc2_03, `ValleyFog` 2: fog banks lie in the low ground away
      from the camera, drift slowly, and cover the units and buildings in them
      as much as the ground under them (no bright mech standing in a grey
      bank). Nothing on the camera's own position when zoomed in close.
- [ ] Desktop, mc2_03: turn `ValleyFog` 0, 1, 2 in MORE OPTIONS; the banks go,
      thin, come back, at once. mc2_01 looks the same at every level.
- [ ] Quest 2, mc2_03, `ValleyFog` 2 (off on GLES by default): note the frame
      time before and after (per-vertex work on the CPU, one more uniform on
      the GPU-lit meshes); the banks match between the eyes.
- [ ] Pi 4, mc2_03, `ValleyFog` 2: frame time before and after.

## Shoreline (`future-features/GRAPHICS-TERRAIN.md`, PR 5)

- [ ] Desktop, a mission with water and `GroundAo` on, `ShorelineLook` 1: a
      broken foam line just off the shore that drifts slowly, a darker, warmer
      wet band on the land above the water line, and a greener tint over the
      shallows; nothing on dry land away from water. Level 2 adds foam bands
      running in to the shore. Level 0 is the stock water.
- [ ] Desktop: `GroundAo` off: stock water at every `ShorelineLook` level
      (the look needs the bake).
- [ ] Quest 2, `ShorelineLook` 1 (off on GLES by default): frame time before
      and after with water on screen (about 40 more instructions on terrain
      pixels, no new fetch); the foam matches between the eyes.
- [ ] Pi 4, `ShorelineLook` 1: frame time before and after.

## Impact decals (`future-features/GRAPHICS-TERRAIN.md`, PR 6)

- [ ] Desktop, a fight on open ground, `ImpactDecals` 2: a dark mark where
      each missed shot lands (thin streaks for lasers, small pocks for
      autocannons, round burns for PPCs, bigger scorches for missiles), a
      wide blast mark where a unit dies or artillery lands, a brief orange
      glow while fresh; marks follow slopes, fade after one to two minutes,
      and freeze while paused. Nothing on water.
- [ ] Desktop: level 1 keeps fewer marks in a long fight; level 0 shows the
      stock craters only.
- [ ] Quest 2, `ImpactDecals` 2 (off on GLES by default): frame time before
      and after in a long fight (up to 256 marks, cut 3 x 3 above 20 wu and 5 x 5 above 60 wu,
      in the crater pass); the marks match between the eyes and do not
      flicker against the ground.
- [ ] Pi 4, `ImpactDecals` 1: frame time before and after in a fight.

## Stall dump (`future-features/STALL-DUMP.md`)

Run under Xvfb on Linux only (GL and GLES): `MC2_STALL_TEST` stalling the
main loop, recovered and killed.

- [ ] **Windows, a stall:** `MC2_STALL_SECONDS=3 MC2_STALL_TEST=10` and
      `mc2.exe -mission mc2_01` (no `-autoexit`): the log has the STALL
      line, then `STALL: minidump ...`, then `STALL: over after ...`, and
      `crashes/<start>-stall.dmp` opens in Visual Studio or WinDbg with the
      main thread in `SDL_Delay` under `gameosmain.cpp`.
- [ ] **Quest:** `MC2_STALL_SECONDS=3 MC2_STALL_TEST=10` in `mc2args.txt`:
      `mc2.log` has the STALL line, `STALL:   #n` frames naming
      `libmain.so` (or the game's library) and `STALL: over after ...`.
      With `MC2_STALL_TEST=120`, close the app from the system menu during
      the stall: the next start keeps `crashes/<start>-hung.log`, or nothing
      if the system's close is taken as a background end (note which).
- [ ] **Quest, the headset taken off** for a minute in a mission, then put
      back on: no STALL line in `mc2.log` (the app is in the background
      while the headset sleeps). If there is one, the sleep needs to count
      as background.
- [ ] **Desktop, a debugger:** the same run under gdb or Visual Studio,
      stopped at a breakpoint for longer than the limit, writes no STALL
      line.

## Graphics options, group 1 (`future-features/GRAPHICS-OPTIONS.md`)

The Pi and the Quest start with these lean (`render_options.h`, `leanDefaults()`) until
someone measures them; the numbers below decide whether a default goes up.

- [ ] **Anisotropic filtering on the Pi 4** (GLES). `scripts/bench.sh --renderers gpu` on
      mc2_01 with `TexAnisoTerrain`, `TexAnisoProps`, `TexAnisoMechs` at 0, 2 (the default,
      4x) and 4 (16x, if the driver offers it: the log says `[GL] anisotropic filtering`).
      Frame time p50 and p95 for each, and does the ground look sharper at a low camera?
- [ ] **Anisotropic filtering on the Quest 2** (GLES, tabletop and all round). The same
      three levels, with the frame timing overlay: does 8x or 16x hold 72 Hz, and how much
      sharper is the table at its lowest angle?
- [ ] **`TexMipBias` on the Quest** at -0.5 and +0.5: does -0.5 shimmer in the headset?
- [ ] **Mipmaps on the flat desktop** (GL, Windows or Linux, a real display): the flat game
      now has them as the headset has had. Trees, fences and other cut-out textures far off:
      do they thin out or vanish? Compare `TexAnisoProps` 0 and 4.
- [ ] **Brightness and gamma on a real display and in the headset** (GL and GLES).
      `ScreenGamma` 1.3 and `ScreenBrightness` +0.5 on mc2_01 and a night mission: do
      shadows and trees open up, do fire and laser glows still look right over the graded
      ground, does the interface stay as it was? On the Quest, the frame time at both 1.0
      and 1.3 (the grade is a `pow` per pixel).
- [ ] **Missile models on a real display** (GL): a battle with LRM and SRM carriers
      (mc2_19). Do the rockets point the way they fly, fan out and land with the hit, is
      the trail at `MissileTrail` 0, 1 and 2 smoke rather than blocks, and does the game
      hold its frame rate with several LRM 20 salvos at once? Is there a hitch at the
      first shot of each launcher kind in a mission (its rocket mesh is cut then), and
      with Omnitech, are its launchers' rockets a rocket and not a piece of the rack?
- [ ] **Missile models and sharp beams on the Quest 2 and the Pi** (GLES, off by
      default there): turn on `MissileModels` and `ProceduralBeams`. Frame time in a
      missile-heavy fight, and in the headset: are the trail puffs (drawn as flat squares
      facing the screen) right in both eyes?
- [ ] **Lit particles at night** (GL and GLES): `VfxLitParticles` on a night mission and a
      day one. Is smoke dark at night and unchanged by day, and are fire and sparks as
      bright as before? Every blended (not additive) effect in the pass is tinted, so
      look at explosions' flame cards too.

## Ground cover (`future-features/GROUND-DETAIL.md`, layer a)

- [ ] **No brightness flash** (headset). mc2_17, looking at stones and tufts while waving
      the pointer about and turning the head, with units moving: the cover's brightness holds
      still. It used to follow whichever unit or building was updated last.
- [ ] Quest 2, mc2_01, full-size VR view and tabletop: stones, tufts and
      bushes stand on the ground in both eyes (no swimming between eyes),
      fade into the ground at their reach without popping, and none sits
      on a road, in water or inside a building. More Options "Ground
      cover" Low (the GLES default) against Off: the frame-time cost
      (`-bench`), which the spec budgets at about 1 ms.
- [ ] Pi 4/400, GLES, mc2_01 at Low against Off: `scripts/bench.sh`
      frame times.
- [ ] Desktop, a display: High, scroll the camera fast across the map: no
      hitch as new ground is gathered, and the cover keeps up.
- [ ] A night or dusk map: the cover is lit as the mechs are, not bright.

## Ground detail (`future-features/GROUND-DETAIL.md`, layer b)

GLES defaults to Stock until these are run: under llvmpipe the pass cost
mc2_01 about 3x (Low) and 4x (High) the stock detail texture's frame time.

- [ ] Quest 2, mc2_01, stereo: More Options "Ground detail" Low and High
      against Stock, `-bench` frame times. If Low fits the frame budget,
      make it the GLES default (`render_options` `leanDefaults()`).
- [ ] Pi 4/400, GLES, mc2_01: the same three with `scripts/bench.sh`.
- [ ] Quest 2, tabletop view, Ground detail High: "Ground detail reach"
      Near, Far and Farthest. The relief reaches across the table at
      Farthest without shimmer or crawling as the head moves; if it does
      shimmer, Far is the setting to recommend.
- [ ] Desktop, a display: High, a low camera at dawn or dusk: the relief
      near the camera is lit from the sun's side, and the ground shows no
      grid or seams in the hex-tiled detail.

## Replay between ticks (PR 343, `planning/log/2026-12-21-replay-check.md`)

- [ ] Quest 2, a stock mission with a salvage drop: call in the salvage
      dropship; it flies in and out without flashing.
- [ ] Quest 2, `MC2_REPLAY_CHECK=1` in `mc2args.txt`, a few minutes of
      mc2_01 and a battle: `mc2.log` has no `[REPLAYCHECK]` or `[REPLAY]`
      line (the GPU mesh path, which smoke runs never draw with).
- [ ] Quest 2, a building destroyed in view: its wreck may flash for one
      tick (a known gap, in the PR); note whether it can be seen.

## Presentation decisions (`ARCHITECTURE-REFACTORING.md`, phase 2)

Nothing here should look or play differently from the build before it. mc2_01 on
the Quest 2, full size, then again after More Options "Tabletop view" on, and on
a phone with `MC2_AR_TABLE=1`:

- [ ] Turn all the way round: units, trees and buildings are there wherever you look,
      none missing or popping in at the edge of view.
- [ ] Terrain edges: full size, the ground fades into the fog on every side; on the
      table it ends in a clean round edge, with no misty ring and no sky.
- [ ] Point at a unit you can see but which is behind where the game camera looks:
      it is not picked. One in front is.
- [ ] Drag a selection box: it lies on the ground, over what it selects.
- [ ] Tabletop framing: every point at the table's near edge can be ordered to,
      none clicks the panel. The same after a second mission in one session, and
      after another resolution is chosen and a mission started. `MC2_XR_PICK_LOG=1` logs
      "the interface leaves N pixels clear" when it changes.
- [ ] HUD placement: the panel, its buttons and the minimap answer where they are
      drawn, before and after "Tabletop view" is switched.
- [ ] Change of view: "Tabletop view" off and on in the middle of a mission, and a
      cut played from the tabletop (`INGAME-CUTSCENES.md`). When the picture comes
      back nothing is missing, and the ground's edge belongs to the view shown.
- [ ] B held with the left stick pans. The compass and tree edges look as before.
- [ ] Frame time in the same scene (`scripts/android/run_bench.sh`), before and after.
- [ ] Clicks (`refactor` phase 3), full size, on the tabletop and on a phone's
      tabletop: pull the trigger on open ground while the hand drifts. One move
      order, to where the dot was when the pull began. Quick taps while many units
      find a path: each is one order, where it was made. Drag boxes still start
      where the trigger was pulled and end where it was let go, also when the hand
      is still and the left stick pans the map under it. With
      `MC2_XR_PICK_LOG=1` the ray's point in "click at mouse" is the one under the dot.
- [ ] Units under the pointer between ticks (`fix/pick-between-ticks`), on a PC at 60 Hz
      or more and on the headset: the cursor over an enemy holds still, with no flicker,
      and each of twenty quick clicks on units selects or attacks, never moves.
- [ ] Pull the trigger as a mission ends: nothing in the next one is ordered.
- [ ] Click a unit that is moving, full size and on the tabletop: a slow pull of the
      trigger selects or attacks it, though it has walked on by the time the trigger
      is let go. Click open ground just ahead of one: a move, not that unit.
- [ ] The picking code moved (`refactor/world-picker`), to behave as before: units,
      walls, ground and the control panel are all pointed at and clicked as they were,
      the beam and dot end on them, and a phone's finger still selects and orders.

## Mod files by layer (PRs 359 to 363, `ARCHITECTURE-REFACTORING.md` phase 4)

Checked by file names and state hashes only: nobody has watched or listened.

- [ ] Desktop, a display and speakers, a mod that replaces a stock film and
      its sound: the mod's film plays with the mod's sound, and with the mod
      off the stock film is back.
- [ ] Desktop or Quest 2, a mod that replaces a terrain texture (cement, for
      example), then stock again: the ground's edges between textures match the
      mod's tiles with it, and stock's without it.
- [ ] **Load time with a mod on the Quest** (`fix/terrain-cache-inputs`, 2026-12-22). The terrain
      cache now also lists the game folder's tiles, and asks the disk for each file's last change.
      Time a mission's load with Omnitech twice in a row, before and after the update (the first
      load after it paints the transitions once more; compare the second). Should be the same
      within a second. If it is longer, how much is the user's decision.

## Footstep sounds (`future-features/FOOTSTEP-SOUND.md`, step 1)

Nobody has heard these yet: every run so far had no sound device. The volumes,
pitches and reaches are first guesses, all in one table at the top of
`mclib/footstep_sound.cpp`. `MC2_LOG=audio:debug` prints a `[STEP]` line for each step.

- [ ] Desktop, speakers: one light and one assault mech walking near the camera.
      Is it plain which is the big one, and does each step fall with its foot?
- [ ] Zoom from right in to right out, over a walking lance: the light mechs go first,
      the assault mechs last, with no sudden cut.
- [ ] A lance and then a full company running: footfalls, not a machine gun or a drone.
      No clicks as a running assault mech's long step is cut off by its next.
- [ ] A battle: no weapon, explosion or voice goes missing or changes pitch, and the steps
      do not drown them. Try More Options "Footstep sounds" at Quiet and Off.
- [ ] Enemies in plain sight are heard; a red sensor contact is not, nor is anything
      in the fog.
- [ ] Pause, 0.25x and 4x game speed: no steps while paused; is 4x bearable, or should it
      be muted?
- [ ] The mech bay and the main menu are silent. Ending a mission in mid-step leaves
      nothing ringing.
- [ ] Quest 2, full size: the same light and assault mechs, near and far as the head moves.
- [ ] Quest 2, tabletop: at the usual distance steps are expected to be silent or nearly
      so; leaning in or zooming in brings them up. Is that right, or should the
      table have footsteps at all?
- [ ] Omnitech and MC2X: steps sound the same as in the stock game.

## Mission load times (`future-features/MISSION-PRELOAD.md`)

A Quest 3 was timed on 2026-12-24 (the figures are in that file, under "Steps"). The Quest 2
and the Pi were not. With `MC2_LOAD_TIMES=1` each load writes `[LOADTIME]` lines to `mc2.log`.

- [ ] Quest 2, `MC2_LOAD_TIMES=1` in `mc2args.txt`: restart the headset, then load `mc2_01`
      and `mc2_14`, each twice. Keep the `[LOADTIME]` and `[GROUNDBAKE]` lines.
- [ ] The same with `MC2_LOAD_THREADS=0` as well: how much the threads save there, and does the
      loading picture stay steady in the headset with them on?
- [ ] The same two runs with Omnitech.
- [ ] Is anything drawn differently from an older build? Look at trees, buildings, mechs, and
      the ground's shadows and tiles.
- [ ] Pi 4 or 400: the first two runs, if the Pi's load time matters to anyone.

## Train cars (`future-features/TRAINS.md`, section 4)

The four cars of `mods/trains` were looked at only in headless stills (desktop GL, llvmpipe).
Install: copy `mods/trains` into the game folder's `mods/`, build `tb_train_cars` and `tb_train`
with `scripts/build_mission.py --mod mods/trains`, run with `MC2_MOD_DEPS=trains`.

- [ ] PC, in a window, `tb_train_cars`: do the engine, boxcar, flat car and tanker read as a
      train at the game's usual zoom? Are the wrecks (south of the standing train, after 15 s)
      good enough? Do the cars cast shadows?
- [ ] `tb_train`: does the moving train look coupled on the straight and at the corner?
- [ ] Quest 2 (GLES): the same two missions; the cars' textures and wrecks draw as on the PC.
- [ ] **Quest (GLES), `m1_0401`, a train car as a sensor contact** (fix/train-car-name-id). With a
      pilot who is a sensor specialist of Elite or Ace rank in the lance (how it was reproduced
      headless; the lance of the 2026-12-31 run was not looked at), play until the train is in sensor range but out of sight: each car should carry
      a red label with its name ("Locomotive", "Boxcar"), and pointing at a car in sight should
      show the same name. Load a save made before this fix and look again. Then
      `grep -c "string id: 4294967295" mc2.log` must say 0 (it said 143,478).

## Full-screen films keep their shape (`fix/film-fit-screen`, 2026-12-24)

Checked from one picture of a headless screen and by arithmetic: nobody has watched.

- [ ] Desktop, stock data with films, a new campaign: the intro film, `cinema1` before the first
      mission and the credits look as they did before (same place, nothing squashed).
- [ ] Desktop or Quest, Omnitech (menus at 1280x1024), a campaign with a `PreVideo`: the film
      is as wide as the screen and people in it are not stretched.

## Saves, repairs and combat from the remaster (`fix/remaster-batch-5`, 2026-12-28)

Checked by unit tests and headless saves and loads only; nobody has played these.

- [ ] Main menu, Load, a campaign save whose campaign is not installed (rename the campaign's
      `.fit` for the test): a dialog says why, and the campaign in play is still there.
- [ ] Order a mech to a repair truck, then destroy the truck during the repair: the mech powers
      up again. Destroy a mech in a repair bay: the bay takes the next one.
- [ ] A turret with two or more barrels: the shots leave the barrels in turn, none from its base.

## Menus and sound from the remaster (`fix/remaster-menus-sound`, 2027-01-01)

Checked by unit tests and headless runs only; nobody has seen or heard these.

- [ ] Options, Sound: move a slider, Cancel: the volume is the old one, now and on the next visit.
- [ ] A mission with rain that ends: the rain sound fades out. Changing the music volume keeps
      a quiet track quiet.
- [ ] Mech shop with one design both deployed and stored: sell the stored one. Its row goes, and
      one sound plays.
- [ ] Salvage screen: the wreck in the picture has the colours it had in the mission.
- [ ] A display wider than 1920 (2560, 3440): the loading screen and the F1 key list are not tiny.

## Keys, HUD and sound from the remaster (`fix/remaster-keys-sound`, 2027-01-01)

- [ ] **Sounds come from the side they are on** (any renderer, stereo or the Quest's
      speakers). In a battle, turn the camera half way round: a unit firing on the left
      of the screen is heard on the left before and after.
- [ ] **RUN and GUARD together** (PR 421): with a unit selected press both. Both buttons
      stay lit, and a click on one of our units guards it at a run.
- [ ] **A quick load** (PR 421): the camera's place, turn and tilt and the music are as
      they were at the save.
- [ ] Any renderer: in Options, move the volume sliders while the music changes:
      the old tune still fades out. Pause, choose Exit, then click where Restart
      and Save are: nothing happens until the question is answered.

## Stock play fixes from the remaster (`fix/remaster-stock-play`, 2027-01-01)

- [ ] **Turning** (any renderer): send a mech backwards, then forwards past its left
      side. It turns the short way to the path.
- [ ] **A salvaged enemy counts** (any renderer): in mc2_09 salvage a mech, save, load
      and go on. The goal to destroy a number of enemies is met with it counted.

## Done

Move items here with the date, the machine and the result.

- [x] Quest 2, blending on the GPU mesh path, mc2_01 (2026-11-02, PR 84):
      the compass and tree edges look right; fly-in frame time unchanged,
      69.4 fps. With the lighting fix: near trees in colour, no step in
      brightness when zooming, no shader link failure on the Adreno driver.
- [x] Pi 400, GLES build, mc2_01 (2026-10-29, at `10401db`): runs, 58.5 fps
      at the 60 Hz vsync cap; software rendering 50.4 (mc2_01) / 67.1
      (mc2_03) fps.
