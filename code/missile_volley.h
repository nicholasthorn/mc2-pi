// code/missile_volley.h
//
// The missile volley Battle Value rates (code/battle_value_loadout.h), read
// once per component by LogisticsComponent::init: rackSize from the Vulkan
// remaster's code/component_rules.h (c5bc87466), with its cases in
// tests/unit/test_battle_value_loadout.cpp, and the missiles that land per
// volley from their LogisticsComponent::init. The game's own missile damage
// does not use these.
#pragma once

#include <algorithm>
#include <string_view>

namespace mc2bv {

// Launchers in a rack, from the component's authored name. Unnumbered MRM
// racks take the smallest numbered MRM rack; other unnumbered missiles are
// single projectiles.
inline int rackSize(std::string_view name) {
    constexpr int kMaxRack = 40;
    struct Family { std::string_view marker; int unnumbered; };
    constexpr Family families[] = {{"LRM", 5}, {"SRM", 2}, {"MRM", 10}, {"Missile/", 1}, {"SR Missile", 2}};
    for (const auto& family : families) {
        const auto marker = name.find(family.marker);
        if (marker == name.npos) continue;
        auto digit = name.find_first_of("0123456789", marker);
        if (digit == name.npos) return family.unnumbered;
        int count = 0;
        while (digit < name.size() && name[digit] >= '0' && name[digit] <= '9') {
            count = count * 10 + name[digit++] - '0';
            if (count > kMaxRack) return 1;
        }
        return count > 0 ? count : 1;
    }
    return 1;
}

// Missiles that land per volley: a streak rack whole, else half the rack
// rounded, at least one.
inline double missilesOnHit(int rack, bool streak) {
    return streak ? rack : std::clamp(static_cast<int>(rack / 2.0 + 0.5), 1, rack);
}

}  // namespace mc2bv
