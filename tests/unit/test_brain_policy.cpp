// tests/unit/test_brain_policy.cpp
//
// The AI rule's brain choice (code/brain_execution_policy.h). The first
// case is the Vulkan remaster's ("ReviewRules/Magic profile is restricted to
// Smarter ABL assets"); the second pins our key normalisation.
#include "doctest.h"

#include "brain_execution_policy.h"

#include <ostream>  // MSVC: doctest prints a string_view through operator<<
#include <string>
#include <string_view>
#include <vector>

TEST_CASE("brain policy: the Magic profile replaces only stock ABL brains, only with no mod") {
    CHECK(mc2::brainpolicy::magicCampaign(""));
    CHECK_FALSE(mc2::brainpolicy::magicCampaign("MC2X-DEE"));
    using mc2::brainpolicy::magicAsset;
    for (const auto key : {"data/missions/corebrain.abx", "data/missions/warriors/patrol.abl"}) {
        CHECK(magicAsset(key, 0).empty());
        CHECK(magicAsset(key, 1, [](auto) { return false; }).empty());
        CHECK(magicAsset(key, 1, [](auto) { return true; }) == magicAsset(key, 1));
        CHECK(magicAsset(key, 1) == std::string("mods/magic-brain-1.45/") + key);
    }
    for (const auto key : {"data/missions/mc2_01.abl", "data/missions/orders.abx",
                           "data/missions/warriors/pilot.fit", "data/missions/warriors/../x.abl"})
        CHECK(magicAsset(key, 1).empty());
    // TechBrain levels (2 to 5) are not ported: they keep the stock brain
    CHECK(magicAsset("data/missions/corebrain.abx", 2).empty());
}

TEST_CASE("brain policy: a path as the game opens it becomes the profile's key") {
    using mc2::brainpolicy::key;
    CHECK(key("data/missions/corebrain.abx") == "data/missions/corebrain.abx");
    CHECK(key("Data\\Missions\\Warriors\\PATROL.ABL") == "data/missions/warriors/patrol.abl");
    CHECK(mc2::brainpolicy::profileKey(key("DATA\\MISSIONS\\COREBRAIN.ABX")));
}

TEST_CASE("brain policy: a mission's brain library has a name its saves record") {
    using namespace mc2::brainpolicy;
    CHECK(libraryName(Library::Stock) == "stock");
    CHECK(libraryName(Library::Magic) == "magic-brain-1.45");
    CHECK(libraryNamed("stock") == Library::Stock);
    CHECK(libraryNamed("magic-brain-1.45") == Library::Magic);
    // a library this build does not have (a TechBrain level, a newer Magic)
    CHECK_FALSE(libraryNamed("techbrain-2").has_value());
    CHECK_FALSE(libraryNamed("").has_value());
}

TEST_CASE("brain policy: Magic runs only with no mod and every stock warrior in the profile") {
    using namespace mc2::brainpolicy;
    CHECK(wantsMagic(1, ""));
    CHECK_FALSE(wantsMagic(0, ""));
    CHECK_FALSE(wantsMagic(2, ""));
    CHECK_FALSE(wantsMagic(1, "MC2X-DEE"));

    const std::vector<std::string> stock = {
        "data/missions/corebrain.abx", "data/missions/mc2_01.abl",
        "data/missions/warriors/patrol.abl", "data/missions/warriors/guard.abi"};
    CHECK(firstMissingWarrior(stock, [](std::string_view) { return true; }).empty());
    // only warriors are asked for, under the profile's folder
    std::vector<std::string> asked;
    firstMissingWarrior(stock, [&](std::string_view p) { asked.emplace_back(p); return true; });
    CHECK(asked == std::vector<std::string>{"mods/magic-brain-1.45/data/missions/warriors/patrol.abl",
                                            "mods/magic-brain-1.45/data/missions/warriors/guard.abi"});
    // a profile without one warrior is named by it
    CHECK(firstMissingWarrior(stock, [](std::string_view p) { return p.ends_with(".abl"); }) ==
          "data/missions/warriors/guard.abi");
}
