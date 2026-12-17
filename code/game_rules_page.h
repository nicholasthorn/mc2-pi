// code/game_rules_page.h
//
// What the GAME RULES screen (code/gamerulesscreen.cpp) shows and does, apart
// from drawing it: which rules this build plays, their names, the slider
// steps and the two preset buttons. The rules themselves are
// code/game_rules.h (planning/future-features/GAME-RULES.md).
#pragma once

#include "game_rules.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace mc2::rules {

// Whether anything in this build reads the rule. The others are shown greyed,
// "(not yet active)". Theirs is ruleActive in gamerulesdialog.cpp; weapon
// supply, combat movement and buying vehicles are live there and not here.
constexpr bool ruleActive(std::string_view key) {
    for (const std::string_view live : {"AI", "CalledShots", "PilotSkillWeight", "Salvage", "CBillMultiplier", "DamageScale",
                                        "BvWeapon", "BvArmor", "BvStructure", "BvExcess"})
        if (key == live) return true;
    return false;
}

inline std::string_view ruleLabel(std::string_view key) {
    constexpr struct { std::string_view key, label; } kLabels[] = {
        {"DropLimitMode", "Drop limit"},       {"DropWeightPurchase", "Buy drop weight"},
        {"DropWeightStep", "Drop weight step"}, {"Heat", "Heat"},
        {"AmmoExplosions", "Ammo explosions"}, {"CalledShots", "Called shots"},
        {"PilotSkillWeight", "Pilot skill weight"}, {"Salvage", "Salvage price"},
        {"CBillMultiplier", "Mission pay"},    {"PurchaseVehicles", "Buy vehicles"},
        {"AI", "Enemy and pilot AI"},          {"WeaponSupply", "Weapon supply"},
        {"CombatMovement", "Combat movement"},
    };
    for (const auto& l : kLabels)
        if (l.key == key) return l.label;
    for (const AdvancedInfo& a : kAdvancedInfo)
        if (a.key == key) return a.label;
    return key;
}

// The value as text. A percent or a switch, or the enum's own label.
inline std::string ruleValueText(const Rule& r, long v) {
    if (r.kind == Kind::Enum) return std::string(r.labels[std::clamp(v, r.lo, r.hi) - r.lo]);
    if (r.kind == Kind::Bool) return v ? "On" : "Off";
    return std::to_string(v) + (r.kind == Kind::Percent ? "%" : "");
}

// How many of an enum's values the screen offers, from lo up: the AI rule's
// TechBrain levels (2 to 5) are the remaster's own AI, which is not ported.
constexpr long offeredValues(const Rule& r) { return r.key == "AI" ? kTechBrainFirst : r.hi - r.lo + 1; }

// The sliders stand on notches, so that the arrow keys and a shaky VR pointer
// land on round values: 25% on the rules page (sliderStep), 5% for the
// Advanced knobs, whose ranges 25% steps would not take through 100%.
constexpr long pageStep(const Rule& r, bool advanced) { return advanced ? 5 : sliderStep(r); }
constexpr int notchCount(long lo, long hi, long step) { return static_cast<int>((hi - lo) / step); }
constexpr int notchOf(long v, long lo, long hi, long step) {
    return static_cast<int>(std::clamp((v - lo + step / 2) / step, 0L, (hi - lo) / step));
}
constexpr long valueAtNotch(int notch, long lo, long step) { return lo + notch * step; }

// BATTLETECH PRESET: the preset's values for the rules on the page that play.
// The AI, the Advanced knobs and the weapon ranges are the player's, and a
// rule nothing reads yet is left alone, or a save would carry it into the
// build that makes it live.
inline void applyBattleTechPreset(GameRules& g) {
    const GameRules preset = battleTechPreset();
    for (const Rule& r : kRules)
        if (ruleActive(r.key) && r.key != "AI") setLong(g, r, getLong(preset, r));
}

}  // namespace mc2::rules
