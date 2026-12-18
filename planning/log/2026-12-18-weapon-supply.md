# 2026-12-18: weapon supply (`weapon-supply`)

The user chose weapon supply and buying vehicles as the next items after the
alpha strike. Spec: `planning/future-features/WEAPON-SUPPLY.md`; ported
from the Vulkan remaster at `c5bc87466`.

- GAME RULES "Weapon supply" is live: Unlimited (the default, the stock
  game), Limited (1), (2) or (3).
- With a limit, the campaign keeps a ledger per weapon type
  (`WeaponSupply`, `code/economy_rules.h`, ported in #232 with its tests):
  a weapon stripped in the mech lab becomes a spare; a weapon fitted uses a
  spare first, else is bought, at most the limit per type per mission; a
  finished mission resets what was bought (`setMissionCompleted`).
- A weapon the campaign does not sell yet can be fitted from a spare only.
  The component list shows it while a spare of it exists, and taking one
  off a mech gives no "unavailable technology" warning, since it is kept.
- The mech lab checks when a weapon is added and when a design is
  accepted, with "Weapon supply exhausted" (string 43260) and no change;
  the two `LogisticsData::acceptMechModifications*` take the weapons from
  the ledger.
- The ledger is saved in the campaign save as a `[WeaponSupply]` block,
  only when it holds something, so a stock campaign saves as before. Our
  `FitIniFile` takes C strings, so the ledger's save and load pass
  `.c_str()` (the one change to the shared header).
- The loadout difference and the check with unsold weapons are pure
  (`code/weapon_supply.h`, `test_weapon_supply.cpp`).

Buying vehicles was not built: in the remaster it rests on their unit
catalogue (combat vehicles as mech-bay units with prices, a vehicle
stockpile from salvage, vehicles dropped into missions), which our
logistics does not have. It is a project of its own, to be sized and
decided (`WEAPON-SUPPLY.md`, last section). Combat movement stays greyed:
it needs their TechBrain layer.

## Verified

- `scripts/check.sh` on desktop GL and GLES (WSL, GCC).
- `-deterministic` hashes unchanged: logistics only.
- Not run: the mech lab by hand (`HARDWARE-TESTS.md`, "Weapon supply"),
  Windows (CI builds it).
