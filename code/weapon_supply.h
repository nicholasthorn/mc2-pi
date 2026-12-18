#pragma once
// The weapon supply rule's checks on a mech lab loadout (WEAPON-SUPPLY.md):
// what a new loadout changes against the old one, and whether the campaign's
// ledger (economy_rules.h) covers it. Pure: no engine headers.

#include "economy_rules.h"

#include <functional>
#include <map>
#include <vector>

namespace mc2::rules {

// Per weapon id: how many more (or, negative, fewer) the new loadout fits
// than the old one. Ids that do not change are left out.
inline std::map<long, long> weaponDelta(const std::vector<long>& newWeapons, const std::vector<long>& oldWeapons) {
    std::map<long, long> delta;
    for (const long id : newWeapons) ++delta[id];
    for (const long id : oldWeapons) --delta[id];
    std::erase_if(delta, [](const auto& entry) { const auto& [id, count] = entry; return count == 0; });
    return delta;
}

// Whether the ledger covers a change: a weapon the campaign does not sell
// comes from spares alone, and the rest from spares and the mission's limit.
inline bool supplyCovers(const WeaponSupply& supply, long cap, const std::map<long, long>& delta,
                         const std::function<bool(long)>& sold) {
    if (!cap) return true;
    for (const auto& [id, count] : delta) {
        const long spare = supply.spare.contains(id) ? supply.spare.at(id) : 0;
        if (count > 0 && !sold(id) && count > spare) return false;
    }
    return supply.allows(cap, delta);
}

} // namespace mc2::rules
