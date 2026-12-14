// code/battle_value_loadout.h
//
// A logistics variant's Battle Value from its loadout: the pure half of the
// Vulkan remaster's code/logistics_battle_value.cpp (variantValue and
// tunedProfile, at c5bc87466), with the variant's numbers passed in rather
// than read from LogisticsVariant, so it can be tested without game data.
// code/logistics_battle_value.cpp fills a Loadout from the engine's classes.
// Also the missile volley it rates: rackSize from their
// code/component_rules.h, and the missiles that land per volley from their
// LogisticsComponent::init.
#pragma once

#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

#include "battle_value.h"
#include "game_rules.h"

namespace mc2bv {

// LogisticsComponent::WEAPON_RANGE, kept here so this header needs no engine one.
inline constexpr int kShort = 0, kMedium = 1, kLong = 2, kNoRange = 3;

enum class PartKind { Weapon, JumpJet, Ecm, Sensor, Other };

// One component, as LogisticsComponent gives it. `value` is the damage
// column: a weapon's damage per hit, an ECM's or sensor's strength.
struct Part {
    PartKind kind = PartKind::Other;
    int id = 0;                 // the component's master ID (weapon range overrides)
    int rangeType = kNoRange;
    double value = 0;
    double missilesOnHit = 1;   // missiles that land per volley; 1 for anything else
    double recycle = 0;
    double heat = 0;
};

struct Loadout {
    double armor = 0;       // LogisticsVariant::getArmor
    double structure = 0;   // the chassis' internal structure, all locations
    double speed = 0;       // LogisticsVariant::getSpeed (the lab speed class)
    double maxHeat = 0;     // LogisticsVariant::getMaxHeat (the sink capacity)
    std::vector<Part> parts;
};

// The Advanced rules' Battle Value weights (code/game_rules.h) applied to the
// shipped profile; stock rules return it untouched.
inline Profile tunedProfile(const Profile& stock, const mc2::rules::GameRules& rules) {
    if (mc2::rules::advancedIsStock(rules)) return stock;
    Profile p = stock;
    p.weaponScale *= rules.bvWeapon / 100.0;
    p.armor *= rules.bvArmor / 100.0;
    p.structure *= rules.bvStructure / 100.0;
    p.excess = rules.bvExcess / 100.0;
    return p;
}

// The variant's value; the inputs mirror their tools/battle_value.py one for one.
inline int loadoutValue(const Loadout& loadout, const Profile& stock, const mc2::rules::GameRules& rules) {
    const Profile profile = stock.version == 2 ? tunedProfile(stock, rules) : stock;
    Variant v;
    v.speed = loadout.speed;
    Components comps;
    double jumpHeat = 0;   // jump jets draw from the sink budget before any weapon does
    for (const Part& c : loadout.parts) {
        if (c.kind == PartKind::Weapon) {
            double reach = c.rangeType == kLong ? profile.rangeLong
                         : c.rangeType == kMedium ? profile.rangeMedium : profile.rangeShort;
            // The Advanced rules' per-class reach replaces the band's for its weapons.
            if (profile.version == 2 && c.rangeType <= kLong) {
                mc2::rules::StockBands bands;
                bands.hi[0] = static_cast<float>(profile.rangeShort);
                bands.hi[1] = static_cast<float>(profile.rangeMedium);
                bands.hi[2] = static_cast<float>(profile.rangeLong);
                const float custom = mc2::rules::overriddenReach(rules.weaponRange, c.id, c.rangeType, bands);
                if (custom > 0.0f) reach = custom;
            }
            if (c.recycle <= 0) continue;
            comps.weapons.push_back({weaponRating(c.value, c.missilesOnHit, c.recycle, reach, profile),
                                     std::trunc(c.heat), std::nullopt});
        } else if (c.kind == PartKind::JumpJet) {
            v.jump = 1;
            jumpHeat += std::trunc(c.heat);
        } else if (c.kind == PartKind::Ecm) {
            comps.ecm = std::max(comps.ecm, c.value);
        } else if (c.kind == PartKind::Sensor) {
            comps.sensor = std::max(comps.sensor, c.value);
        }
    }
    v.heatBudget = std::max(0.0, loadout.maxHeat - jumpHeat);
    return compute({loadout.armor, loadout.structure}, v, comps, profile);
}

// 0 when there is no profile (the data file is missing or invalid).
inline int loadoutValue(const Loadout& loadout, const Profile* stock, const mc2::rules::GameRules& rules) {
    return stock ? loadoutValue(loadout, *stock, rules) : 0;
}

// Launchers in a rack, from the component's authored name (their
// mc2::components::rackSize). Unnumbered MRM racks take the smallest
// numbered MRM rack; other unnumbered missiles are single projectiles.
inline constexpr int kMaxRack = 40;
inline int rackSize(std::string_view name) {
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
// rounded, at least one. Used only to rate the weapon; the game's own
// missile damage is unchanged.
inline double missilesOnHit(int rack, bool streak) {
    return streak ? rack : std::clamp(static_cast<int>(rack / 2.0 + 0.5), 1, rack);
}

}  // namespace mc2bv
