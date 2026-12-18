# Alpha strike and alpha-strike heat

Status: built (2026-12-18). The user chose it as the next item after
the crash bundle. It makes the two heat knobs of the GAME RULES screen
(`GAME-RULES.md`, step 16 of `REMASTER-ALIGNMENT.md`) do something. Ported
from the Vulkan remaster at `c5bc87466`.

## Problem

`MissionInterfaceManager::alphaStrike` is the 2001 empty stub, so a player
cannot order a mech to fire everything at once. The GAME RULES screen shows
"Heat generated" and "Heat dissipation" greyed: in the remaster they scale
the heat an alpha strike costs, and we have no alpha strike.

## What the remaster does (phase 1 of its heat)

- **Q** with mechs selected and a target under the cursor (or, without one,
  the first selected mech's current target) orders every selected player
  mech to attack that target with an alpha strike.
- When the order runs, the mech **arms** if its heat allows the salvo: every
  working weapon with ammunition is made ready to fire now, and stays marked
  for 60 ticks (2 seconds).
- A marked weapon that fires adds its heat to the mech (`heat_model.h`,
  milli-heat integers). Normal fire never adds heat: a game without Q plays
  exactly as before.
- A salvo is allowed when the mech's heat plus the salvo's heat fits its
  capacity: the chassis's heat value (its `.csv`, row 4 column 5) plus its
  working heat sinks. A destroyed sink lowers the capacity; a repaired one
  restores it.
- Heat bleeds off at the capacity per `CoolSeconds` (20 s) whatever the
  load, so a full mech is cold again in 20 s.
- `data/defs/rules/heat.fit` may change `CoolSeconds` and the window; it is
  optional, and a missing or invalid one gives the defaults.
- "Heat generated" scales the heat of each marked shot; "Heat dissipation"
  scales the cooling time. At 100% both leave the numbers alone.
- An illegal alpha order (no weapons ready, too hot, not a mech, a melee
  attack) fails with the "illegal order" radio line, and the mech is left
  without that attack order. Q never targets a unit of ours.
- Not in phase 1: AI alpha strikes, heat thresholds and effects, any HUD for
  heat. The "Heat" rule row (AI pulling back when hot) stays greyed.

## How ours differs

- **Ticks.** Theirs counts the 30 Hz simulation ticks of their order queue
  (item 15). Ours runs that tick only in VR, `-bench` and `-deterministic`
  (step 1, #313) and keeps no count of it, while flat play still steps by
  the frame; so the tick here is the mission clock in thirtieths of a
  second (`floor(scenarioTime * 30)`), and a mech cools by the ticks that
  passed since its last update. On the fixed tick that is one tick per
  update, as theirs. When the tick runs everywhere and counts, this can
  read its count and nothing else changes.
- **The order runs** where every order runs: `TacticalOrder::execute` in
  the pilot's update. Theirs first queues player orders for the next tick.
- **Multiplayer.** The alpha flag travels as attack method 3 in the order's
  2-bit method field (method 3 is unused; theirs does the same), so a host
  and a client agree. A client sends the order to the host, which arms.
- **Saves.** Heat stays out of saves (their phase 1 calls it transient): a
  loaded mission starts every mech cold. The order's flag fits in the
  padding of `TacOrderAttackParams`, so the saved structs keep their sizes.
- **State hash.** Heat is not in `[STATEHASH]`. Without Q it stays zero.

## Tests

- `heat_model.h` already has `test_heat_model.cpp`; add the tick adapter
  (ticks from the clock, cooling over several ticks) and the method
  encoding.
- `-deterministic` mc2_01 and mc2_19 at 3000 frames keep `b0a33e94` and
  `c69d4bf5` (stock rules, no Q).
- A scripted run that issues an alpha strike: the mech arms, the marked
  weapons fire, its heat rises and falls back to zero.

## Affected areas

Game (mission GUI key, tactical orders, mech heat), data
(`data/defs/rules/heat.fit`), the GAME RULES rows. Renderer, platform,
saves and VR untouched.
