# Buying vehicles (a GAME RULES rule): sizing

Status: sized, not built. **Decided 2026-12-18: left greyed.** The user
chose "buying vehicles" with weapon supply (#317) as the next items;
weapon supply was built, this was sized first because it rests on pieces
we do not have, and the user then chose to leave the rule greyed ("not yet
active"). Read from the Vulkan remaster at `c5bc87466`; kept here in case
bought vehicles are wanted later.

## The rule in the remaster

"Purchase vehicles", off by default. On, the purchase screen sells combat
vehicles (tanks, APCs, scout cars: every `VEHICLE` row of the object table
that the unit table does not mark "never sold") beside the mechs. A bought
vehicle sits in the mech bay, joins the force group, takes its drop weight
and drops into the mission like a mech, driven by a standard vehicle
pilot: it uses none of the MechWarriors and cannot be refitted in the mech
lab. Off, a vehicle a campaign hands out itself (an "authored" unit) still
works; nothing else is sold.

## What it takes here

The mission side is already there: our `MISSION_LOAD_SP_LOGISTICS` spawns
each force-group unit from its object number and CSV, as theirs, so a
vehicle variant drops as a vehicle. We also have the vehicle chassis
(`LogisticsVehicle`), its icon (`VehicleIcon`) and a camera that shows a
vehicle (`SimpleCamera::setVehicle`, used by the encyclopedia). The rest is
logistics, in three PRs:

1. **Vehicles as units** (the largest). `LogisticsData::addVehicle` makes
   each vehicle a `LogisticsVariant` too (ids from 32768, as theirs), with a
   vehicle flag on the chassis, a price (`vehiclePrice`: its rated price, or
   a price per ton with a minimum), and the purchase rule
   (`purchase_catalog.h`'s `listed` / `purchasable`, pure, with their tests).
   The purchase screen lists them under the rule; the mech bay shows them
   with the vehicle camera and icon; the mech lab skips them.
2. **Pilots and the drop.** A vehicle gets the standard vehicle pilot
   (`getVehiclePilot`), does not count as an empty seat on the pilot screen,
   and draws no MechWarrior pay or maintenance. A run checks it spawns under
   our control and fights, on both renderers.
3. **The campaign across missions.** The save names a vehicle so that it
   loads back whatever the load order (their "identity" save), and the
   mission end, which today only looks at BattleMechs
   (`setMissionCompleted`), removes a destroyed vehicle and keeps a
   surviving one. A pre-existing save must load unchanged.

Not needed for buying: their vehicle stockpile, salvaged vehicles kept
apart from the bay, and their pilot salary and maintenance economy, which
we have not ported.

Size: about the alpha strike's size twice over, in three PRs; most of the
risk is in the save and the mission end (lost or duplicated units).
Default off keeps stock play and hashes unchanged.

## Questions, if it is taken up

- **Build it?** Recommended only if bought vehicles are wanted in the
  campaigns: stock data's vehicles were made as enemies and support units
  (balance unknown), and nothing in our campaigns needs it.
- If yes: whether a vehicle takes a force-group slot (theirs: yes) and
  counts against the drop weight (theirs: yes).
