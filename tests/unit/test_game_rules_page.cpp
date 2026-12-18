// The GAME RULES screen's logic (code/game_rules_page.h)
#include "doctest.h"

#include "game_rules_page.h"

#include <ostream>      // MSVC: doctest prints the string_views it compares
#include <set>
#include <string>

using namespace mc2::rules;

TEST_SUITE_BEGIN("GameRulesPage");

TEST_CASE("every rule has a name of its own") {
    std::set<std::string> seen;
    for (const Rule& r : kRules) {
        CHECK(ruleLabel(r.key) != std::string_view());
        seen.insert(std::string(ruleLabel(r.key)));
    }
    for (const Rule& r : kAdvancedRules) seen.insert(std::string(ruleLabel(r.key)));
    CHECK(seen.size() == kRuleCount + kAdvancedCount);
    CHECK(ruleLabel("CBillMultiplier") == "Mission pay");
    CHECK(ruleLabel("DamageScale") == "Damage per hit");
    CHECK(ruleLabel("NoSuchRule") == "NoSuchRule");
}

TEST_CASE("the rules something reads are active, the rest are not") {
    int active = 0;
    for (const Rule& r : kRules) active += ruleActive(r.key);
    for (const Rule& r : kAdvancedRules) active += ruleActive(r.key);
    CHECK(active == 13);
    CHECK_FALSE(ruleActive("Heat"));
    CHECK(ruleActive("HeatGeneration"));
    CHECK(ruleActive("HeatDissipation"));
    CHECK(ruleActive("WeaponSupply"));
    CHECK_FALSE(ruleActive("CombatMovement"));
}

TEST_CASE("values as text") {
    const GameRules g;
    CHECK(ruleValueText(kRules[*find("AI")], g.ai) == "Original");
    CHECK(ruleValueText(kRules[*find("CBillMultiplier")], 75) == "75%");
    CHECK(ruleValueText(kRules[*find("DropWeightStep")], 5) == "5");
    CHECK(ruleValueText(kRules[*find("DropWeightPurchase")], 0) == "Off");
}

TEST_CASE("the AI rule offers Original and Magic only") {
    CHECK(offeredValues(kRules[*find("AI")]) == 2);
    CHECK(offeredValues(kRules[*find("CalledShots")]) == 3);
}

TEST_CASE("every slider has a notch on its stock value and at both ends") {
    const GameRules stock;
    const auto check = [&](const Rule& r, bool advanced) {
        if (!isSlider(r)) return;
        CAPTURE(r.key);
        const long step = pageStep(r, advanced);
        CHECK((r.hi - r.lo) % step == 0);
        const long v = getLong(stock, r);
        CHECK(valueAtNotch(notchOf(v, r.lo, r.hi, step), r.lo, step) == v);
        CHECK(valueAtNotch(0, r.lo, step) == r.lo);
        CHECK(valueAtNotch(notchCount(r.lo, r.hi, step), r.lo, step) == r.hi);
    };
    for (const Rule& r : kRules) check(r, false);
    for (const Rule& r : kAdvancedRules) check(r, true);
}

TEST_CASE("a value off the notches or the range shows at the nearest one") {
    CHECK(notchOf(112, 50, 200, 25) == 2);
    CHECK(notchOf(113, 50, 200, 25) == 3);
    CHECK(notchOf(-5, 50, 200, 25) == 0);
    CHECK(notchOf(900, 50, 200, 25) == 6);
}

TEST_CASE("the BattleTech preset sets the live page rules and nothing else") {
    GameRules g;
    g.ai = 1;
    g.damageScale = 150;
    g.weaponRange[2] = 250;
    applyBattleTechPreset(g);
    CHECK(g.calledShots == kCalledFloors);
    CHECK(g.pilotSkillWeight == 150);
    CHECK(g.salvage == kSalvageScarce);
    CHECK(g.cbillMultiplier == 75);
    // the player's own
    CHECK(g.ai == 1);
    CHECK(g.damageScale == 150);
    CHECK(g.weaponRange[2] == 250);
    // not live yet
    CHECK(g.heat == kHeatMC2);
    CHECK(g.dropLimitMode == kDropTonnage);
    CHECK(g.ammoExplosions == kAmmoExplMC2);
    CHECK_FALSE(g.dropWeightPurchase);
}

TEST_SUITE_END();
