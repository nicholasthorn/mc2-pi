// tests/unit/test_brain_policy.cpp
//
// The AI rule's brain choice (code/brain_execution_policy.h). The first
// case is the Vulkan remaster's ("ReviewRules/Magic profile is restricted to
// Smarter ABL assets"); the second pins our key normalisation.
#include "doctest.h"

#include "brain_execution_policy.h"

#include <string>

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
