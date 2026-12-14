// tests/unit/test_game_rules_start.cpp
//
// code/game_rules_start.h: the rules a new campaign or a single mission
// starts from (stock, then each mod's data/config/game_rules.cfg in load
// order, then the player's own options.cfg keys), and which GameRules keys
// options.cfg keeps when the game rewrites it.

#include "doctest.h"

#include "game_rules_start.h"

#include <string>
#include <vector>

using namespace mc2::rules;

TEST_CASE("start rules: nothing set is stock")
{
    CHECK(startRules({}, "") == GameRules{});
    CHECK(startRules({}, "[MechCommander2]\r\nl MusicVolume = 64\r\n") == GameRules{});
}

TEST_CASE("start rules: a mod sets defaults, the player's keys win")
{
    const std::vector<ModRulesFile> mods = {{"base-mod", "Salvage = 2\nCbillMultiplier = 150\n"},
                                            {"top-mod", "Salvage = 0\n"}};
    const GameRules modOnly = startRules(mods, "");
    CHECK(modOnly.salvage == kSalvageGenerous);   // the higher mod, applied last
    CHECK(modOnly.cbillMultiplier == 150);

    const GameRules player = startRules(mods, "[MechCommander2]\r\nl GameRulesCBillMultiplier = 200\r\n");
    CHECK(player.salvage == kSalvageGenerous);
    CHECK(player.cbillMultiplier == 200);
}

TEST_CASE("start rules: bad lines are reported and skipped")
{
    std::vector<std::string> report;
    const GameRules g = startRules({{"bad-mod", "Nonsense = 1\nSalvage = 9\nSalvage = 2\n"}}, "", &report);
    CHECK(g.salvage == kSalvageScarce);
    REQUIRE(report.size() == 3);
    CHECK(report[0].find("bad-mod") != std::string::npos);
    CHECK(report[0].find("unknown rule") != std::string::npos);
    CHECK(report[1].find("out of range") != std::string::npos);
    CHECK(report[2].find("sets Salvage=2") != std::string::npos);
}

TEST_CASE("start rules: the add-on selection is not taken from options.cfg")
{
    const GameRules g = startRules({}, "s GameRulesMods = \"magic\"\r\n");
    CHECK(g.mods.empty());
}

TEST_CASE("options.cfg keys: a default player writes none")
{
    CHECK(cfgEntriesToSave(GameRules{}, GameRules{}, "").empty());
}

TEST_CASE("options.cfg keys: a value that differs from the baseline is kept")
{
    GameRules g;
    g.cbillMultiplier = 200;
    g.purchaseVehicles = true;
    const auto out = cfgEntriesToSave(g, GameRules{}, "");
    REQUIRE(out.size() == 2);
    CHECK(out[0].key == "GameRulesCBillMultiplier");
    CHECK(out[0].type == 'l');
    CHECK(out[0].text == "200");
    CHECK(out[1].key == "GameRulesPurchaseVehicles");
    CHECK(out[1].type == 'b');
    CHECK(out[1].text == "TRUE");
}

TEST_CASE("options.cfg keys: a stored key equal to the baseline is still kept")
{
    // A player who wrote the stock value under a mod that changes it keeps
    // their line; dropping it would let the mod's value back in.
    GameRules baseline;
    baseline.salvage = kSalvageScarce;
    const GameRules g;   // the player's own key set it back to stock
    const auto keep = cfgEntriesToSave(g, baseline, "l GameRulesSalvage = 1\r\n");
    REQUIRE(keep.size() == 1);
    CHECK(keep[0].key == "GameRulesSalvage");

    // And a stored key equal to the baseline, with no mod, is written again.
    const auto same = cfgEntriesToSave(GameRules{}, GameRules{}, "  l gamerulessalvage = 1\r\n");
    REQUIRE(same.size() == 1);
    CHECK(same[0].text == "1");
}

TEST_CASE("options.cfg keys: a commented-out key does not count")
{
    CHECK(cfgEntriesToSave(GameRules{}, GameRules{}, "// l GameRulesSalvage = 1\r\n").empty());
}

TEST_CASE("options.cfg keys: written lines read back to the same rules")
{
    GameRules g;
    g.cbillMultiplier = 175;
    g.salvage = kSalvageScarce;
    g.purchaseVehicles = true;
    g.weaponRange[0] = 120;
    std::string text;
    for (const CfgEntry& e : cfgEntriesToSave(g, GameRules{}, ""))
        text += std::string(1, e.type) + " " + e.key + " = " + e.text + "\r\n";
    CHECK(startRules({}, text) == g);
}
