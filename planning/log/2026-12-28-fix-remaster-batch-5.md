# Save, repair and combat fixes from the Vulkan remaster, batch 5 (2026-12-28)

Branch `fix/remaster-batch-5`. Their `main` read at `8f8195664` (0.2.1).

**Saving and loading**

- Trigger areas (a script's "tell me when a unit enters here") are in the save;
  a loaded mission had none, so its script waited for ever. Optional lines in
  `[ScriptState]`: older saves still load (90298b5a9).
- Saving no longer opens the ground under every gate, and forgets who owns it,
  in the battle that goes on and in the save (78955b333, which spares the
  battle only). A shut gate's ground is shut as the save loads. The play-on
  check no longer needs its exception for it.
- A campaign save that cannot be loaded here (other version, damaged, campaign
  or mech missing) says so at the main menu and leaves the campaign in play
  alone (139cb1843, smaller). Not asked by the in-mission load: a single
  mission's save names no campaign.
- An objective about a unit that no longer exists no longer stops the save
  (5657fbc9d); a shot in flight is saved exactly (ed1f849e6).

**Repairs and combat**

- A repair bay is freed when its mech is lost, disabled, given other orders or
  has no path (889c27431); a mech shut down for a repair wakes when its truck
  is lost (d2288650f); a truck with no path gives up after five seconds
  (3bb9d9342).
- From 5dc68215e: a leg's impaired status follows its damage, not its message;
  vehicles check the line of sight to a point target; a mech's weapons know
  which arm they are on; turrets fire from each barrel in turn, never from a
  barrel the model lacks; a gate keeps the nearest unit in its way.

Verified on Linux x64 (GCC), headless: unit tests and builds on desktop GL and
GLES; save and load runs on mc2_10 and mc2_24 (GL) and mc2_12 (GLES); the menu
walks (GL). Play-on, 100 ticks: mc2_10 and mc2_16 pass. mc2_05, 07, 12 and 24
differ in one thing, the same as on `pi-port` without this branch: a gate that
stood open when saved opens again after the load (about 20 ticks). Windows,
Clang and arm64: CI. Not played by anyone.
