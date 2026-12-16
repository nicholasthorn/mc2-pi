// code/weapon_ranges.h -- the firing window of one weapon, with the Advanced rules' per-class range overrides applied.
//
// WHAT: weaponRangeWindow(masterId, lo, hi) gives the [min, max] range in meters of the weapon's range band (gamesys.fit [WeaponRanges],
// the global WeaponRanges table) unless the published rules set a custom Short / Medium / Long reach for the weapon's class.
// WHY: every site that asks "how far does this weapon reach" used to index WeaponRanges by the weapon's band; going through one function
// keeps the to-hit gate, the AI's fire ranges and the weapon ratings agreeing (theirs: the mech lab and the HUD too; ours do not show it yet). With stock rules it returns WeaponRanges[band] untouched.
#pragma once

#include "weapon_range_rules.h"

class FitIniFile;

// The window of master component `masterId` (a weapon, read from the master list); {0, 0} for a master that is not in a band.
void weaponRangeWindow(long masterId, float& lo, float& hi);
// The same for a caller that already knows the band (the mech lab's component, before any master list exists).
void weaponBandWindow(long masterId, long band, float& lo, float& hi);
inline float weaponMaxRange(long masterId) { float lo = 0, hi = 0; weaponRangeWindow(masterId, lo, hi); return hi; }
// True while any weapon range is customised in the published rules: callers that scale other numbers by the change use it to leave stock alone.
bool weaponRangesCustom();
// The bands of the game data in use, read from gamesys.fit as a mission does: for the menus, where no mission has filled WeaponRanges yet.
mc2::rules::StockBands readStockWeaponRanges();
// A mission's load, new or saved: fills WeaponRanges and the optimal range points from the open gamesys.fit.
void loadWeaponRanges(FitIniFile& gameSystemFile);
