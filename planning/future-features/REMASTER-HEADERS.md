# Pure-logic headers from the Vulkan remaster

Status: step 14 of `REMASTER-ALIGNMENT.md`. The files below are copied
byte for byte from `ThranduilsRing/mc2-vulkan-remastered` at `c5bc87466`
(checked out as `../mc2-vulkan-remastered`). Nothing in the game calls them
yet: they build into `mc2_tests` only (71 cases), and the features that use them
(Battle Value, the game-rules dialog, the Magic AI rule) are step 16.

## Licence

Their `LICENSES.md` sorts the tree into three buckets: Microsoft's 2002
shared source (EULA.txt), alariq's GPLv3 platform layer, and "remaster code
(2025-)", MIT "where marked". New contributions are MIT unless they modify a
file of the first two buckets. Every file here is new in the remaster (none
derives from a 2002 or alariq file), so each is MIT by that rule, though no
file carries a licence line of its own. Either way they sit in this
GPLv3 tree on the same terms as the code we already took from that project:
MIT code may be combined into GPLv3 code with its notice kept, and the
first two buckets are the licences this tree already has.

To keep the files identical to theirs, the notice is this document, not a
header comment in each file.

## Files

| File | What it is | Their tests (`tests/unit/`) | Ported cases |
|---|---|---|---|
| `code/game_rules.h` | the game rules: one struct, the descriptor table, validation, the `options.cfg` keys (`GameRules<Key>`), mod and ruleset files, the `[GameRules]` save block, the published snapshot | `test_game_rules.cpp` (44) | 13 word for word, 1 trimmed, 3 of ours |
| `mclib/campaign_mods.h` | the comma-separated mod selection `game_rules.h` stores | (through `test_game_rules`) | |
| `code/weapon_range_rules.h` | per weapon class Short / Medium / Long reach for the Advanced rules | (through `test_game_rules`) | 5 (in `test_game_rules.cpp`) |
| `code/heat_model.h` | integer heat model for the alpha-strike rule | `test_heat_model.cpp` (7) | 7, one without its save round trip |
| `code/economy_rules.h` | C-Bill payout multiplier, salvage price, weapon supply ledger | `test_economy_rules.cpp` (9) | 9 |
| `code/battle_value.h`, `.cpp` | the Battle Value calculator, coefficients read from `data/defs/rules/battle_value.fit` | `test_battle_value.cpp` (9) | 9 |
| `code/battle_value_tiers.h`, `.cpp` | Battle Value tier names and colours, `data/defs/ui/battle_value_tiers.fit` | `test_battle_value_tiers.cpp` (5) | 5 |
| `code/difficulty_estimate.h` | the lance against the mission: a difficulty tier per stock mission | `test_difficulty_estimate.cpp` (5) | 5 |
| `code/dropweight_rules.h` | buying extra drop weight: price curve and ledger | `test_dropweight_rules.cpp` (8) | 8 |
| `code/attack_goal_rules.h` | attack goal choice by distance to the target (their mc2_02 kiting fix) | `test_attack_goal_rules.cpp` (6) | 6 |
| `data/defs/rules/battle_value.fit`, `data/defs/ui/battle_value_tiers.fit` | the data the two Battle Value files read | | |
| `code/sim_tick_clock.h` | the fixed 30 Hz tick's clock (item 15, `SIM-TICK.md` step 1), taken later on the same terms; `Mission::update` runs it | `test_sim_tick_clock.cpp` (10) | 10 word for word |
| `code/sim_speed.h` | game speed's clamp, cycle and multiplayer 1x (`SIM-TICK.md` step 2), on the same terms; the speed button uses its cycle, our keys `game_speed.h` | (through `test_sim_tick_clock`) | 2 (in `test_sim_tick_clock.cpp`) |

The data files live under `data/defs/`, their layout; the repository's
`.gitignore` ignores `data`, so they are tracked with `git add -f`. The test
build copies `data/defs` next to `mc2_tests`, and `tests/unit/test_repo_root.h`
points their `MC2_REPO_ROOT` there (theirs finds the checkout at run time).

### What the tests changed

- `test_battle_value.cpp`, `test_battle_value_tiers.cpp`: one include,
  `test_repo_root.h`, where theirs force-includes their own.
- `test_dropweight_rules.cpp`: two calls of `Ledger::add`, which is
  `[[nodiscard]]`, are cast to `void` (our tests build with `-Werror`).
- `test_heat_model.cpp`: the save round trip in "alpha arms once" is cut;
  it goes through their save v2 codec (`mech_value_codec.h`), which this
  port does not have (`SAVE-COMPAT.md`).
- `test_sim_tick_clock.cpp`: as theirs since game speed (`SIM-TICK.md`
  step 2) brought `sim_speed.h`; step 1 had cut its two game-speed cases.
- `test_game_rules.cpp`: the cases that need only the header are kept as
  they are. Not ported: the cases through `LogisticsMissionInfo`, their
  `Gates/` preferences, campaign add-on mounting
  (`campaign_mod_catalogue.h`), the dialog layout file and the drop-down hit
  test. Three cases of ours stand in for them: the `options.cfg` keys
  without the Preferences writer, the published snapshot under a guard, and
  the `[GameRules]` block through our `FitIniFile` (an adapter passes the
  header's `std::string_view` keys as C strings).

## Not taken (yet)

- `code/component_rules.h`: the mech lab's hardpoint rules; it needs error
  codes we lack (`NO_COMPATIBLE_MOUNT`) and their location table.
- `code/logistics_battle_value.*`: the engine side of Battle Value
  (a variant's value from its loadout). Taken in step 16 part 1, adapted:
  its maths is ours in `code/battle_value_loadout.h` (tested without game
  data), with their `rackSize` from `component_rules.h`.
- `code/brain_execution_policy.*`: the per-mission brain choice behind the
  Magic and TechBrain AI rules. Step 16 for the Magic part; TechBrain is
  not ported.
- `mclib/terrain_lod_rules.h`, `code/missile_model.h`: their renderer.

`game_rules.h` declares two functions it does not define,
`legacyCampaignMods()` and `publishDirectStartRules()` (theirs are in
`code/prefs_io.cpp`, with the preferences they read). Nothing calls them
here yet; the code that wires the rules into the game (step 16,
`GAME-RULES.md`) defines them or the link fails.

## Keeping them in step

When the snapshot moves, copy the files again and diff the tests; a change
here that is not theirs goes in a separate file, never in these. A
cppcheck false positive in one is suppressed in `scripts/cppcheck_gate.py`
(`ADOPTED_SUPPRESS`), not in the file.
