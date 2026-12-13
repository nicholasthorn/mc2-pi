# Save games: ours, stock and the Vulkan remaster

Status: checked 2026-12-13 (step 6 of `REMASTER-ALIGNMENT.md`, section A),
nothing to change. A read of the save code of `pi-port` (`a8670547`), stock
(alariq's first commit, `305ad87`) and the remaster at `c5bc87466`; nothing was
built or run for this, so struct sizes are the pinned constants
(`code/ondisksizes.cpp`, theirs `save_layout_guard.h`) plus field-list diffs.

## Verdict

- **Ours still writes the stock format**, for campaign saves and for
  in-mission saves. Our additions are two optional FIT blocks that a stock
  reader skips. No accidental divergence was found, so nothing is fixed here.
- **The remaster's saves are no longer stock**, despite "unchanged" in their
  docs: in-mission saves are a new format, and campaign saves gained keys and
  a version that ours (and stock) refuse.
- **Saves that load in both** are not reachable by a fix on our side. Their
  in-mission format would have to be adopted whole (a container, tagged
  records, other struct sizes), and their campaign saves carry state for
  features we do not have. Re-check when items 13 and 14 (their file splits
  and pure-logic headers) bring their save code here.

"Stock" means the stock field lists and packet order. Neither tree can load a
2001 Win32 save byte for byte: both build 64-bit, and `MoverData` holds
vtable pointers (ours restores them, `restoreLoadedVtables` in `mover.cpp`).

## Campaign saves (FIT text, `LogisticsData::save` / `load`)

| Item | Ours | Remaster | Stock reader |
|---|---|---|---|
| `[Version] VersionNumber` | 10004, `==` on load | 10004, or 10005 when a variant sits on a revised chassis layout; loads both | 10004 only |
| Hired pilots | optional block `[HiredPilots]` (`Count`, `PilotN`), written only after a hire: Omnitech's `hirePilot` | `[General] HiredPilotCount`, `HiredPilot{n}`: hires from their campaign economy, another feature | skips both |
| MC2X campaign globals | optional `[MC2XCampaignGlobals]`, written only when a value is set (`campaignglobals.cpp`) | none | skips it |
| `[General]` extras | none | `PendingSalaries`, `PendingMaintenance`, `RpLedgerPending`, `ActiveMod`, `ModDeps` | skips them |
| Vehicles | stock `InventoryN` | `[VehicleStockpile]`; salvaged vehicles move out of `InventoryN` into it | loses them |
| `[Career]` | none | optional | skips it |
| Mission info | stock keys | adds `DropWeight*`, `[GameRules]`, `[WeaponSupply]` | skips them |
| `VariantN` | stock keys | adds layout keys; a revised layout writes `LayoutChassis` in place of `Chassis` | fails on `LayoutChassis` |
| `PilotN` | stock | stock | |

So a stock or our campaign save loads in theirs, losing our hired pilots and
MC2X globals. Theirs loads in ours only when it is a 10004 save without a
revised layout, and then loses their stockpile, economy, career and rules.

## In-mission saves (packet file, `Mission::save` in `saveload.cpp`)

Ours against stock: the same packet sequence and version stamp
(`00.06.01.0614`, `version.h`, compared with `strcmp` on load). Every
difference is deliberate and none changes the bytes on Windows x64:

- Before saving, MC2X airlifted units are put down (`mc2xunits::putDownAll`):
  behaviour, not format.
- The watch list and the MOVE special-area count and map size are `int32_t`
  where stock had `long`: the same 4 bytes on Windows; the MOVE reader takes 4
  or 8 bytes, so older Linux saves still load.
- Text keys read with `readIdInt` instead of `readIdLong`: the same text.
- Warriors' saved global path stays 50 steps (`MAX_SAVED_GLOBAL_PATH`) while
  the live one grew to 120: a longer path is saved as none rather than
  overrunning (`movesavebounds.h`). A fix, same size.
- Stock's off-by-one (`parts[0..N-1]` saved as `Part1..PartN`) is kept: no code
  reads it back (`Part::Load` has no caller).

On Linux (LP64) the structs are larger, so a Linux save does not load on
Windows; `ondisksizes.cpp` pins both sizes.

The remaster against stock, a new format:

1. Packet 0 is `"MC2SAVE.V2"` and their build stamp is `00.06.02.1016`; they
   load only their own stamps, so stock and our saves are refused there, and
   theirs are refused here.
2. A combat-clock packet after the FIT packet; tagged records for the object
   manager header, the watch list and the static warrior data; a section
   container after `END` (`CMDR`, `TEAM`, `WRLD`, `ANIM`, `ORDQ`, `BRN1`,
   `FIX1` and others).
3. Larger structs: `MoverData` 3000 to 3288 bytes, `MechData` 3704 to 3992,
   `GroundVehicleData` 3136 to 3424 (an `InventoryItem.hardpointId`), and
   `WeaponBoltData` 580 to 600.
4. FIT packet: `PartsFormat = 2` (they fixed the off-by-one), more camera,
   terrain and mission interface keys.
5. A save from another mission or mod set is refused before teardown.

## Our own state in saves

Multiplayer and VR store nothing in save files (no key or packet for them in
the save code). The Android resume save, written when the system may close
the app in the background (`resume.ims` in the save folder, the mission's
name in `resume.txt` beside it, `mechcmd2.cpp`), is an ordinary in-mission
save in the same format; it is dropped when its version stamp is not this
build's.

## Not checked

Nested save types beyond the pinned outer sizes (`BodyLocation`,
`MoverControl`, `TacticalOrder`); whether the remaster's camera, interface and
objective readers need their new keys; how the remaster reads a campaign save
with no `[GameRules]` or `ActiveMod`. A run of a stock save in both games
(needs a Windows build of theirs) is still the real test.
