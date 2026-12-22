// tests/unit/test_presentation.cpp
//
// presentation: the decisions that follow from what the game is shown on. Each
// value is checked by itself, so that one can change without the others.

#include "doctest.h"

#include "gos_presentation.h"

using mc2::presentation::Session;
using mc2::presentation::controlsFor;
using mc2::presentation::viewFor;

namespace {

// a gamepad on a desktop is no part of the session: it plays as kFlat
constexpr Session kFlat = {};
constexpr Session kForcedPaths = {.forcedPaths = true};
constexpr Session kHeadset = {.headset = true};
constexpr Session kHeadsetTable = {.headset = true, .tabletop = true};
constexpr Session kPhoneTable = {.phoneTable = true, .tabletop = true};

}  // namespace

TEST_SUITE("Presentation, the picture") {

TEST_CASE("meshes go to the GPU on every VR render path") {
    CHECK_FALSE(viewFor(kFlat).gpuMeshes);
    CHECK(viewFor(kForcedPaths).gpuMeshes);
    CHECK(viewFor(kHeadset).gpuMeshes);
    CHECK(viewFor(kHeadsetTable).gpuMeshes);
    CHECK(viewFor(kPhoneTable).gpuMeshes);
}

TEST_CASE("the interface has mipmaps where everything is minified") {
    CHECK_FALSE(viewFor(kFlat).interfaceMipmaps);
    CHECK(viewFor(kForcedPaths).interfaceMipmaps);
    CHECK(viewFor(kHeadset).interfaceMipmaps);
    CHECK(viewFor(kPhoneTable).interfaceMipmaps);
}

TEST_CASE("the whole terrain window is drawn where an eye can look anywhere") {
    CHECK_FALSE(viewFor(kFlat).wholeWindow);
    CHECK(viewFor(kForcedPaths).wholeWindow);
    CHECK(viewFor(kHeadset).wholeWindow);
    CHECK(viewFor(kHeadsetTable).wholeWindow);
    CHECK(viewFor(kPhoneTable).wholeWindow);
}

TEST_CASE("the ground fades out before the window's edge, except on a table") {
    CHECK_FALSE(viewFor(kFlat).edgeFade);
    CHECK(viewFor(kForcedPaths).edgeFade);
    CHECK(viewFor(kHeadset).edgeFade);
    CHECK_FALSE(viewFor(kHeadsetTable).edgeFade);
    CHECK_FALSE(viewFor(kPhoneTable).edgeFade);
}

TEST_CASE("the sky is drawn except round a table") {
    CHECK(viewFor(kFlat).sky);
    CHECK(viewFor(kForcedPaths).sky);
    CHECK(viewFor(kHeadset).sky);
    CHECK_FALSE(viewFor(kHeadsetTable).sky);
    CHECK_FALSE(viewFor(kPhoneTable).sky);
}

TEST_CASE("the player looks from their own eyes, and a forced desktop as if so") {
    CHECK_FALSE(viewFor(kFlat).trackedView);
    CHECK(viewFor(kForcedPaths).trackedView);
    CHECK(viewFor(kHeadset).trackedView);
    CHECK(viewFor(kHeadsetTable).trackedView);
    CHECK(viewFor(kPhoneTable).trackedView);
}

TEST_CASE("the drag box lies on the ground where the game's screen is not seen") {
    CHECK_FALSE(viewFor(kFlat).groundOverlays);
    CHECK(viewFor(kForcedPaths).groundOverlays);
    CHECK(viewFor(kHeadset).groundOverlays);
    CHECK(viewFor(kPhoneTable).groundOverlays);
}

}

TEST_SUITE("Presentation, the controls") {

TEST_CASE("Ctrl with the stick pans in a headset, and turns the light on a desktop") {
    CHECK_FALSE(controlsFor(kFlat).stickPans);
    CHECK(controlsFor(kHeadset).stickPans);
    CHECK(controlsFor(kHeadsetTable).stickPans);
    CHECK(controlsFor(kPhoneTable).stickPans);
}

TEST_CASE("forcing the VR render paths leaves a keyboard's Ctrl alone") {
    CHECK_FALSE(controlsFor(kForcedPaths).stickPans);
    // nor does it change a headset that also has it set
    CHECK(controlsFor({.headset = true, .forcedPaths = true}).stickPans);
}

}

TEST_SUITE("Presentation, text entry") {

TEST_CASE("typing is slow on the headset and the phone's tabletop") {
    CHECK_FALSE(controlsFor(kFlat).typingIsSlow);
    CHECK(controlsFor(kHeadset).typingIsSlow);
    CHECK(controlsFor(kHeadsetTable).typingIsSlow);
    CHECK(controlsFor(kPhoneTable).typingIsSlow);
}

TEST_CASE("forcing the VR render paths leaves text entry alone") {
    CHECK_FALSE(controlsFor(kForcedPaths).typingIsSlow);
    // nor does it change a headset that also has it set
    CHECK(controlsFor({.headset = true, .forcedPaths = true}).typingIsSlow);
}

}
