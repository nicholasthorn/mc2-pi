// tests/unit/test_presentation.cpp
//
// presentation: the decisions that follow from what the game is shown on.

#include "doctest.h"

#include "gos_presentation.h"

using mc2::presentation::Session;
using mc2::presentation::View;
using mc2::presentation::viewFor;

namespace {

constexpr Session kFlat = {};
constexpr Session kHeadset = {.headset = true};
constexpr Session kHeadsetTable = {.headset = true, .tabletop = true};
constexpr Session kPhoneTable = {.phoneTable = true, .tabletop = true};
constexpr Session kForcedPaths = {.forcedPaths = true};

// what follows from the VR render paths, whatever turned them on
void checkVRPaths(const View& view, bool on)
{
    CHECK(view.gpuMeshes == on);
    CHECK(view.interfaceMipmaps == on);
    CHECK(view.wholeWindow == on);
    CHECK(view.trackedView == on);
    CHECK(view.groundOverlays == on);
    CHECK(view.stickPans == on);
}

}  // namespace

TEST_SUITE("Presentation") {

TEST_CASE("a flat game takes none of it") {
    checkVRPaths(viewFor(kFlat), false);
    CHECK_FALSE(viewFor(kFlat).edgeFade);
    CHECK_FALSE(viewFor(kFlat).typingIsSlow);
}

TEST_CASE("the VR render paths: a headset, a phone's tabletop, or forced") {
    checkVRPaths(viewFor(kHeadset), true);
    checkVRPaths(viewFor(kHeadsetTable), true);
    checkVRPaths(viewFor(kPhoneTable), true);
    checkVRPaths(viewFor(kForcedPaths), true);
}

TEST_CASE("the ground fades out before the window's edge, except on a table") {
    CHECK(viewFor(kHeadset).edgeFade);
    CHECK(viewFor(kForcedPaths).edgeFade);
    CHECK_FALSE(viewFor(kHeadsetTable).edgeFade);
    CHECK_FALSE(viewFor(kPhoneTable).edgeFade);
}

TEST_CASE("typing is slow on the headset and the phone's tabletop") {
    CHECK(viewFor(kHeadset).typingIsSlow);
    CHECK(viewFor(kHeadsetTable).typingIsSlow);
    CHECK(viewFor(kPhoneTable).typingIsSlow);
}

TEST_CASE("forcing the VR render paths leaves text entry alone") {
    CHECK_FALSE(viewFor(kForcedPaths).typingIsSlow);
    // nor does it change a headset that also has it set
    CHECK(viewFor({.headset = true, .forcedPaths = true}).typingIsSlow);
}

}
