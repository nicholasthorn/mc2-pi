# Game rules, Battle Value and the Magic AI rule

Status: part 1 landed (#235); part 2 landed (#250); part 3: the live AI,
C-Bill and salvage rules landed (#264), the brain library recorded in saves
landed (#269), pilot skill weight and called shots landed (#282), damage
and weapon ranges landed, the two heat knobs act on the alpha strike
(`ALPHA-STRIKE.md`), weapon supply is built (`WEAPON-SUPPLY.md`); the
GAME RULES screen is built on the ImGui overlay (PR #291). Step 16 of
`REMASTER-ALIGNMENT.md`, written 2026-12-13 from the Vulkan remaster at
`c5bc87466`. Needs step 14 (the headers, `REMASTER-HEADERS.md`, #232) and
the Magic Brain mod loading (`magic_brain_compat.py`, `tdebugstring`,
PR #230). The decisions marked **(ask)** were answered on 2026-12-13
(see "Decisions").

## Problem

The remaster lets a player choose rules per campaign (AI, economy, combat,
drop limits) on a Game Rules screen, rates every mech with a Battle Value,
and shows an estimated difficulty of the lance against the mission. We have
none of it. Its pure parts came over in step 14 and are used by nothing.

## What theirs does

- **Rules** (`code/game_rules.h`): 13 rules on the page and 7 Advanced
  knobs, each with a key, range and default; every default is the stock
  game. Stored three ways, all keyed by the rule's name: `options.cfg` as
  `GameRules<Key>` (the defaults a new campaign or a single mission starts
  from), the campaign save as a `[GameRules]` block written only when a rule
  differs from stock, and ruleset / mod files (`data/config/game_rules.cfg`).
  Precedence: stock, then mods in load order, then the player's
  `options.cfg` keys. A networked game always plays stock rules.
- **Published snapshot**: `mc2::rules::publish()` at mission start (and
  after a save loads); the simulation reads `mc2::rules::current()`.
- **Which rules are live there**: AI, called shots, pilot skill weight,
  salvage, C-Bill multiplier, weapon supply, vehicle purchase, combat
  movement and the Advanced knobs. Drop limit mode, drop weight purchase,
  heat and ammo explosions are shown greyed "(not yet active)".
- **AI rule**: 0 Original (stock ABL), 1 Magic Enhanced, 2 to 5 TechBrain.
  Magic: `brain_execution_policy.h` sends every open of the stock
  `data/missions/corebrain.abx` or a stock warrior brain to
  `mods/magic-brain-1.45/<same path>`, but only with no active mod (a
  modded campaign keeps its own library) and only when the profile is
  installed. TechBrain is their own AI layer; not ported.
- **Battle Value** (`battle_value.*`, `logistics_battle_value.*`): a
  variant's value from its armor, structure, speed, jump jets and each
  weapon's damage, recycle, reach and heat against the sink budget,
  coefficients in `data/defs/rules/battle_value.fit`. Shown only as the
  mech bay's "ESTIMATED DIFFICULTY: <tier>" line
  (`difficulty_estimate.h`: the lance against a table of the 24 stock
  missions, scaled by pilot skills and the AI rule). Nothing caps a drop by
  BV yet.
- **Dialog** (`gamerulesdialog.cpp`, 973 lines): built on their GuiRuntime
  and ImGui, with a mods column (their add-on catalogue). Not portable as
  code; the layout and behaviour are the spec.

## Proposal

Three PRs, each behind defaults that play exactly as today.

### 1. Battle Value and the difficulty line (S)

- Copy `code/logistics_battle_value.*` (their engine side) and adapt it to
  our `LogisticsVariant` / `LogisticsComponent` (names match stock).
- The profile (`data/defs/rules/battle_value.fit`) is built into the game
  from this repo, as it is not mc2srcdata's; a loose or mod copy overrides
  it, and one that does not parse means no estimate, never a STOP. (Built in
  PR #235.)
- The mech bay shows "ESTIMATED DIFFICULTY: <tier>" for the stock campaign
  (`mc2_01` to `mc2_24`); other campaigns show nothing, as theirs.
- Tests: their `test_battle_value` goldens already pass (step 14); add one
  for a stock variant through our logistics classes (Mad Cat Prime 3500).
- No save, mod or play change.

### 2. Rules core: options.cfg, the snapshot, the save block (S)

- `mc2::rules::publish()` at mission start: single missions and new
  campaigns take the `options.cfg` keys (`loadCfgText` on the file's text);
  a campaign takes its save's block. Networked games publish `GameRules{}`.
- Campaign saves: `writeFit` in `LogisticsMissionInfo::save`, `readFit` in
  `load`. Default rules write nothing, so a default campaign saves byte for
  byte as today and old saves load with stock rules. **(ask)** This is the
  first change to our save files since `SAVE-COMPAT.md`: a save with
  non-default rules gains a `[GameRules]` block that older builds ignore.
- Mod rules files (`data/config/game_rules.cfg` in a mod layer) apply under
  the player's keys. **(ask)** A mod can then change rule defaults, which
  changes how that mod plays.
- Not taken: their `Mods` selection and `newCampaignDefaults()` (Magic AI
  and two Magic packs on for every new campaign). Ours keeps `GameRules{}`
  for new campaigns. **(ask)** confirm.
- Built (PR #250):
  - `code/game_rules_start.h` (pure, `test_game_rules_start.cpp`): the
    start rules (stock, the mods' rule files lowest priority first, the
    player's keys) and which keys `options.cfg` keeps.
  - `CPrefs::gameRules`, read at load; `save()` writes back each key that
    differs from the mods' defaults or that the file already held, as the
    2001 writer rewrites the whole file.
  - `gos_ModLayerTexts` reads one file from every mod layer.
  - `LogisticsMissionInfo` holds the campaign's rules, saved and read
    through `code/game_rules_fit.h` (their `readFit` / `writeFit` through
    our `FitIniFile`). A new campaign, a single mission and the start-up
    campaign take `prefs.gameRules`.
  - `LogisticsData::publishRules` at `Mission::init` and after an
    in-mission save is restored; `MPlayer` publishes stock. The snapshot is
    logged (`[GAME_RULES]`) only when it is not stock.
  - Nothing reads the rules yet but the mech bay's estimate (the AI rule):
    part 3 makes them live.

### 3. The dialog and the live rules (M)

- Built (PR #264), the live rules:
  - AI Magic Enhanced: `ablFileOpenCB` reads the stock corebrain and
    warrior brains from `mods/magic-brain-1.45` with no active mod and the
    profile installed (`code/brain_execution_policy.h`, theirs, pure part
    only); otherwise the original brains, with a warning.
  - C-Bill multiplier in `LogisticsData::endMission`, salvage price on
    the salvage screen (`economy_rules.h`).
  - An in-mission save's rules are read from its logistics packet before
    the brains load (`code/game_rules_save.h`).
- Built (this PR), one brain library per mission:
  - The library (stock or Magic) is decided once, when the mission's
    corebrain first loads (`code/brain_library.h`). Magic needs the
    profile to hold every stock warrior brain (the archives' and the loose
    ones), so no warrior runs stock against Magic's library; otherwise the
    whole mission runs the original brains, with a warning naming the
    first one missing.
  - `Mission::save` records it after the logistics data (`[MissionBrains]`
    `Library`, `code/game_rules_save.h`); `Mission::load` rebuilds the
    brains from that library, whatever the AI rule says now, and refuses a
    save whose library this install cannot run (as a wrong version is
    refused) before anything is torn down. A save from before the record
    loads as in #264.
- Built (#282), the to-hit rules:
  - Pilot skill weight scales the gunnery skill in the to-hit chance of
    movers and turrets (`code/called_shot_floor.h`, theirs verbatim; 100
    returns the skill unchanged).
  - Called shots: Off drops the aim for both sides (fire time, the to-hit
    chance, the radio line, and the aim orders show the refused cursor);
    Floors raises the aimed modifiers to at least 0.30 / 0.45 / 0.50 and
    keeps the aimed chance at least 30% / 45% / 50%, never above the
    unaimed chance; Classic is the shipped game.
  - Decided 2026-12-15: our default is **Classic**, the stock game here.
    Theirs is Floors, their own fix (ISSUE-9) that was never shipped here,
    so `game_rules.h` differs from theirs in that default and its label.
  - Decided with it: a campaign save made between #250 and #282 with any
    rule that is not stock recorded `CalledShots = 1` (the old default,
    which did nothing then). It loads as recorded, so it plays with Floors.
  - Not ported: their Floors also makes an aimed missile volley land on the
    called location (ISSUE-9 S2, `WeaponBolt::setAimedTarget`), which needs
    their weapon-bolt save record. Floors here is the hit-chance part only.
- Built (PR #291), the screen: `code/gamerulesscreen.*` draws it on the
  ImGui overlay, `code/game_rules_page.h` holds what it shows and does.
  - The GAME RULES button is in Options, on the Gameplay tab beside the
    difficulty: the main menu has no free place, and the options open both
    at the start and between missions. Not in a mission, whose rules are
    fixed when it starts, nor in multiplayer, which plays stock.
  - From the start menu it edits the player's rules (`options.cfg`); from a
    campaign or a solo mission, that one's, and `options.cfg` stays as it is.
  - OK keeps the rules with the other options; the options' ACCEPT applies
    them and CANCEL drops them, as for the difficulty.
  - Tabs: the page's rules, the Advanced knobs, the weapon ranges. The help
    line follows the pointer or the keys. DEFAULTS is stock with what the
    mods set. The AI row says when Magic cannot run, and why.
  - BATTLETECH PRESET sets the live page rules only, and leaves the AI, the
    Advanced knobs and the ranges: a save with a rule that does nothing yet
    would start playing it in the build that makes it live.
  - `-uismoke`: `gamerules` from `options-gameplay`, with `+preset`,
    `+advanced` and `+ranges`; part of `smoke.sh`'s walk.

- Decided 2026-12-14: the screen is an ImGui window, as the remaster's
  `gamerulesdialog.cpp`, built with the ImGui overlays (alignment item 17).
  The stock data has no layout for a 2001-GUI screen, and one built now
  would be replaced then. Until then the rules are set in `options.cfg` or
  a mod's `game_rules.cfg`.
- What the screen holds (first sketched as a 2001-GUI screen beside the
  MODS entry of PR #224): one row per page rule from `kRuleOfRow`, value
  buttons that cycle enum values, sliders on notches
  (`valueFromSlider` / `nudgeValue`), the help line from `ruleDescription`,
  DEFAULTS and BATTLETECH PRESET buttons, ACCEPT writes `options.cfg`.
  Opened between missions, it edits the campaign's rules.
- Live rules in this PR **(ask: which)**, each a no-op at its default:
  - **AI: Original / Magic Enhanced.** The `brain_execution_policy.h`
    redirect in `ablFileOpenCB`, profile at `mods/magic-brain-1.45` with
    the compat warriors from `magic_brain_compat.py`. TechBrain levels are
    hidden. Magic falls back to Original when the profile is not installed.
  - **C-Bill multiplier, salvage**: `economy_rules.h` in
    `LogisticsData::endMission` and the salvage price.
  - **Pilot skill weight, called shots**: the to-hit code (built, above).
  - **Advanced knobs.** The BV weights are live since part 2. Damage
    (`applyDifficultyWeapon`: hits by mechs, vehicles and turrets, and
    all the player's) and the weapon ranges (`code/weapon_ranges.h`: the
    to-hit gate, the fire ranges the AI plans with, turrets) are built.
    Their turrets check a hit against the stock range whatever the rule;
    ours use the rule's, within the turret type's `AttackRadius`. A low
    damage scale rounds the weakest hits down to nothing (at 10%, those
    under 2.5 points), as theirs does. Heat generation scales the heat each shot of an
    alpha strike adds, and heat dissipation how fast it bleeds off
    (`ALPHA-STRIKE.md`), as theirs.
  - **Weapon supply**: the mech lab's ledger of spare and bought weapons
    (`WEAPON-SUPPLY.md`).
  - Every other rule shows greyed "(not yet active)": as theirs, and
    also combat movement (their TechBrain layer) and buying vehicles
    (their unit catalogue), live there and not ported.
- Tests: the dialog's row table and value cycling are pure
  (`test_game_rules` already pins `kRuleOfRow`); each live rule gets a test
  at its consumer, and `-deterministic` runs of mc2_01 must give the same
  `[STATEHASH]` with default rules before and after.

## Affected areas

Game (logistics, mech bay, main menu, ABL file open, combat for the live
rules), data (`data/defs/`), save format (block only when non-default),
build (`build_gamedata.sh`). Renderer, platform and VR untouched.

## Verification

- Unit tests per PR; `scripts/check.sh`.
- With default rules: `-deterministic` state hash of mc2_01 and mc2_19
  unchanged; a stock save loads and saves byte for byte.
- With Magic chosen: mc2_01 plays 3000 frames and logs
  "ABL: Magic brain running".
- UI walk: main menu to GAME RULES and back, values persist in
  `options.cfg`.

## Decisions (2026-12-13)

1. **Save block: yes.** A campaign with non-default rules saves a
   `[GameRules]` block; default rules write nothing.
2. **Mod rules files: yes.** A mod's `data/config/game_rules.cfg` sets
   rule defaults, under the player's `options.cfg` keys, as theirs.
3. **New campaigns keep stock rules** (`GameRules{}`), not their
   `newCampaignDefaults()`.
4. **Live first: the AI rule, the C-Bill multiplier and salvage.** Pilot
   skill weight and called shots follow in a later PR, then the Advanced
   knobs.

## Open questions

- BV as a drop limit (`DropLimitMode = Battle Value`) is not active in
  theirs either; leave it greyed until they define it.
