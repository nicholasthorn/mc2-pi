# 2026-12-18: alpha strike (`alpha-strike`)

The user chose the alpha strike as the next item after the crash bundle.
Spec: `planning/future-features/ALPHA-STRIKE.md`; ported from the Vulkan
remaster's phase 1 at `c5bc87466`.

- **Q** (a new hotkey, "Alpha Strike", 43259, appended to the command table
  so saved hotkeys keep their places) orders every selected mech of ours to
  attack the target under the cursor, or the first selected mech's own
  target. `MissionInterfaceManager::alphaStrike` was the 2001 empty stub.
- When the order runs (`TacticalOrder::execute`), a mech arms if its heat
  allows the salvo: every working weapon with ammunition is ready now and
  marked for 2 seconds. A marked weapon that fires adds its heat; normal
  fire adds none. Capacity is the chassis's heat (its CSV) plus its working
  sinks, the mech lab's ones included (`resetComponents` leaves those out of
  the inventory, so they are counted apart, as theirs). Heat bleeds off at
  the capacity per 20 s (`heat_model.h`, already ported in #232).
- Our 30 Hz tick (item 15, step 1) runs only in VR, `-bench` and
  `-deterministic` and keeps no count, so a tick is a thirtieth of a second
  of mission time and a mech cools by the ticks since its last update
  (`code/alpha_heat.h`, unit tested against one tick at a time).
- The order's flag travels as attack method 3 (unused, the remaster's
  encoding), so multiplayer needs no new message; it sits in padding, so the
  saved structs keep their sizes. Heat is not saved: a loaded mech is cold.
- GAME RULES: "Heat generated" and "Heat dissipation" are live.
- `data/defs/rules/heat.fit` is optional: a mod may change the cooling time
  and the window; the defaults are built in.
- Bench scenarios take `b Alpha = TRUE`: the player's mechs attack with alpha
  strikes and `[ALPHA]` lines give their heat every 15 frames.

Review (`/simplify`, own bug pass): Q over one of our own units would have
ordered an attack on it; it now refuses a friend as a normal attack does.
One order builder (`TacticalOrder::initAlphaStrike`) for Q and the bench,
one heat-sink sum, one chassis read; a normal shot skips the heat work
when nothing is marked. Left as theirs: an alpha strike refused for heat
leaves the mech without that attack order (the illegal-order radio line).

After merging `pi-port` (the 30 Hz tick, step 1, #313): mc2_01, mc2_03 and
mc2_17 give #313's baselines (`b0a33e94`, `e8e233d2`, `34001205`) and
mc2_19 `ee06cdba`, the same on desktop GL and GLES; the alpha scenario as
below, state hash `ea2b2be9` on both.

Verified on Linux x64 under Xvfb (llvmpipe): `-deterministic` mc2_01 and
mc2_19 at 3000 frames keep `b0a33e94` and `c69d4bf5` on desktop GL and
GLES. An alpha scenario on mc2_19 (orders every 900 frames): the five mechs
arm, heat rises to at most its capacity (59,384 of 61,000), the marks lapse
after 60 ticks, heat drains at capacity per 20 s and is zero by frame 705,
and the next order arms them again; the same `[ALPHA]` lines and state hash
(`f06618b8`) twice on GL and once on GLES. `check.sh` on both renderers.
Not run: a person pressing Q (`HARDWARE-TESTS.md`, "Alpha strike"),
Windows, the network, the Quest.

Not built (theirs has none in phase 1 either): AI alpha strikes, heat
effects and thresholds, a heat display; the "Heat" rule (the AI pulling back
when hot) stays greyed. No Quest controller button gives Q yet.
