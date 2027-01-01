# Menus and campaigns from the Vulkan remaster, batch 9 (2027-01-01)

Branch `fix/remaster-menus-campaign`. Their `main` read at 1d95a99dd3. Faults a
player can see in the menus with the stock game, and those a mod's data shows.

**Campaign saves**

- A campaign save that owns a mech this install does not have is refused, and
  says which. It loaded without the mech, and the next save made that permanent
  (fcfd23a751, 8da7cde72f, 35ee5c4ae7). In our own checker
  (`code/campaignsavecheck.*`), with tests. A save inside a mission is checked
  elsewhere and does not look at the campaign's mechs yet.
- A new campaign shows the first-time help on the results screen again
  (396baa3ac0).
- A solo mission starts without the last campaign's script variables and hired
  pilots (3f21b86fe0, ec8b614b04).
- A mech that comes back keeps the very design it went out with, when two share
  a name (9319129098).

**Mech bay, lab and shop**

- Modifying a mech the store also has changes the stored one, not the deployed
  one (ff7a4e9b97). A mech that is gone, or the last one sold, does not stay on
  show (e33df42490, e93a06487f, d2c1a4e8c9). The part of a
  row the list does not show cannot be clicked, dragged or sold (a5a5f1dede).
- A component let go near where it was goes back, even in a mech over its heat
  limit (5c122c2cc7, 1b92fb6b43).
- With the weapon supply rule, the player's own designs are listed when
  recovered weapons cover them (483ea87975).
- A component icon whose name starts with 0 is not dropped (48cb4aba64).

**Mission selection, briefing and results**

- The last mission's film does not play on for one without a film
  (1b225b56f3).
- The solo map picker opens the maps of the furthest save, and those done in its
  current group; OK with nothing chosen is ignored (c697375820).
- A hidden mission is neither offered nor picked after a win (cfcf7c3d4f,
  d2c1a4e8c9).
- A solo map with no DropWeightLimit gets 300 tons, as in a campaign, and not
  an uninitialised number.
- No blank row for a briefing without text (c2c5ad7d87), and its hidden buttons
  are not hit (906bbb6de3); map texts up to 4095 characters (9b2c611899).
- Done on the pilot review cannot start its exit twice (a45f5e7377); the salvage
  countdown does not start again (a89c470dbe); pilots who share a name are all
  listed (ed06df6951).
- Only films called `credits` and `cinema5` end a campaign, not every name that
  begins so (d25c8348f7).

**Encyclopedia**

- Each vehicle name is listed once (8809ac8d0a, b3afefd17b). Stock has no
  doubles, Omnitech has five.
- More than 256 mechs or vehicles, or 255 buildings, no longer overrun its
  lists (02769c5fe9, e68b3f1cbb). Held where the lists are made, so the shop
  and the component lists are safe too.
- A vehicle file without one of its parts does not count the part before it
  twice (69526b685f).

**Widgets and options**

- A text field can be made writable again, and Shift+Right stops at its end
  (60787248be, 97031b4cb6). Lists no longer scroll twice, and their bar fits
  what is left after a removal (16bddc0e47, e19fd6a241).
- A held scroll arrow goes at one speed at every frame rate, and the bar's tab
  follows the pointer (a68f7d0185).
- A key that a hidden command already uses for the same action is refused
  (2884072c4a, e681b65c1a, 3fa2f82ed1).
- An animated button is drawn from where it belongs, not from where its last
  frame was (1ea3bd60b6).
- The times in the save list are freed (f260452f17).

**Left**

- Two pilots who share a display name still share their results: theirs knows a
  pilot by his file, ours carries only the name out of a mission.
- After a win in a campaign that skips logistics, theirs goes straight to
  loading (part of 903bbf5e3f). Ours shows mission selection with its launch
  button, which works, and no data here could test the change.
- A player name with a double quote is still cut at it (73a2a17596).
- Encyclopedia fractions (72cd3ec9a8): the texts they go in take whole numbers.

**Checked**: Linux x64 desktop GL, GCC: build, unit tests, cppcheck, missions
mc2_03 (saved, loaded, resumed), mc2_05, mc2_10 and mc2_16, and the menu walks.
GLES, Clang, arm64 and Windows: built by CI only. Not seen on a screen.
