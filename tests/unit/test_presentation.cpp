// tests/unit/test_presentation.cpp
//
// presentation: the decisions that follow from what the game is shown on.

#include "doctest.h"

#include "gos_presentation.h"

using mc2::presentation::Session;

namespace {

constexpr Session kFlat = {};
constexpr Session kHeadset = {true, false, false};
constexpr Session kPhoneTable = {false, true, false};
constexpr Session kForcedPaths = {false, false, true};

}  // namespace

TEST_SUITE("Presentation") {

TEST_CASE("the VR render paths: a headset, a phone's tabletop, or forced") {
    CHECK_FALSE(mc2::presentation::drawsVRPaths(kFlat));
    CHECK(mc2::presentation::drawsVRPaths(kHeadset));
    CHECK(mc2::presentation::drawsVRPaths(kPhoneTable));
    CHECK(mc2::presentation::drawsVRPaths(kForcedPaths));
}

TEST_CASE("names are suggested on the headset and the phone's tabletop") {
    CHECK_FALSE(mc2::presentation::suggestsNames(kFlat));
    CHECK(mc2::presentation::suggestsNames(kHeadset));
    CHECK(mc2::presentation::suggestsNames(kPhoneTable));
}

TEST_CASE("forcing the VR render paths leaves text entry alone") {
    CHECK_FALSE(mc2::presentation::suggestsNames(kForcedPaths));
    // nor does it take the names from a headset that also has it set
    CHECK(mc2::presentation::suggestsNames({true, false, true}));
}

}
