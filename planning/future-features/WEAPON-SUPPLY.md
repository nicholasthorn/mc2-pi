# Weapon supply (a GAME RULES rule)

Status: being built (2026-12-18). The user chose it with buying vehicles
as the next item after the alpha strike. It is one of the rules live in
the Vulkan remaster and greyed here (`GAME-RULES.md`, step 16 of
`REMASTER-ALIGNMENT.md`). Ported from the remaster at `c5bc87466`.

## The rule

"Weapon supply": MC2 Default (Unlimited), Limited (2), Limited (1),
Limited (3). Off (unlimited) is the stock game and the default.

With a limit, the mech lab keeps a ledger per weapon type for the campaign
(`WeaponSupply` in `code/economy_rules.h`, already here with its tests):

- A weapon taken off a mech and saved that way becomes a **spare**.
- Fitting a weapon uses a spare first; otherwise it is **bought**, and at
  most the limit of each weapon type may be bought per mission.
- Finishing a mission resets what was bought; spares stay.
- A weapon the campaign does not sell yet can be fitted only from a spare,
  so a salvaged mech's advanced weapon can be moved to another mech. The
  component list shows such a weapon while a spare of it exists; taking an
  unavailable weapon off a mech gives no "unavailable technology" warning,
  since it is kept (other unavailable components still warn).
- Adding a weapon the ledger cannot cover, or saving a design that needs
  more than it allows, shows "Weapon supply exhausted" and changes nothing.
- The ledger is saved in the campaign save as a `[WeaponSupply]` block, only
  when it holds something: a stock campaign saves as before.

## Ours against theirs

The same ledger, call sites and message. Ours keeps the edited loadout on
the mech being modified (`currentlyModifiedMech`), not in a separate
`modifiedVariant`, and its dialog text is a string resource. The ledger's
counting of a loadout's weapons is pure and unit tested
(`code/weapon_supply.h`).

## Tests

- `test_economy_rules.cpp` (the ledger) and new `test_weapon_supply.cpp`
  (the difference between two loadouts, and the check with unavailable
  weapons).
- `-deterministic` hashes unchanged (logistics only).
- By hand (`HARDWARE-TESTS.md`): the mech lab with Limited (1).

## Affected areas

Game (mech lab, logistics data, campaign save, the GAME RULES row), the
string resources. Renderer, platform, missions and VR untouched.

## Buying vehicles

Not part of this. In the remaster it rests on their unit catalogue
(`purchase_catalog.h`, `logisticsdata_availability.cpp`): combat vehicles
as mech-bay units with prices, a vehicle stockpile from salvage, and
vehicles dropped into missions. Our logistics has no vehicle units besides
the support vehicles, so it is a project of its own, to be sized and
decided separately.
