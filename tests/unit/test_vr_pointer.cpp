// tests/unit/test_vr_pointer.cpp
//
// vr_pointer: the click, hold, drag and release sequences a player makes with a
// VR controller, frame by frame, and what the game's mouse is told.

#include "doctest.h"

#include "utils/vr_pointer.h"

using vr_pointer::Input;
using vr_pointer::Output;
using vr_pointer::Pointer;

namespace {

const uint32_t kLeft = 1u, kRight = 4u;

// the ray on open ground that shows at u on the game's screen
Input onWorld(float u, float pull = 0.0f, uint32_t buttons = 0)
{
    Input in;
    in.located = true;
    in.worldValid = true;
    in.worldX = in.worldAlphaX = u;
    in.worldY = in.worldAlphaY = 0.5f;
    in.worldPoint = {true, u * 1000.0f, 0.0f, 0.0f};
    in.pull = pull;
    in.buttons = buttons;
    return in;
}

Input onHud(float u, float pull = 0.0f, uint32_t buttons = 0)
{
    Input in = onWorld(0.9f, pull, buttons);
    in.onQuad = true;
    in.hudU = u;
    in.hudV = 0.8f;
    return in;
}

// the ray at the sky: the game has nothing to pick
Input onSky(float pull = 0.0f, uint32_t buttons = 0)
{
    Input in = onWorld(0.5f, pull, buttons);
    in.worldValid = false;
    in.worldPoint = PointerWorldPoint();
    return in;
}

// the controller out of sight: no ray, so no answer from the game either
Input noPose(float pull = 0.0f, uint32_t buttons = 0)
{
    Input in = onSky(pull, buttons);
    in.located = false;
    return in;
}

}  // namespace

TEST_SUITE("VR pointer") {

TEST_CASE("the cursor follows the ray over the world and the interface") {
    Pointer p;
    Output out = p.update(onWorld(0.3f));
    CHECK(out.place == Output::MOVE);
    CHECK(out.u == 0.3f);
    CHECK(out.world.x == 300.0f);
    CHECK(p.target() == vr_pointer::TARGET_WORLD);
    out = p.update(onHud(0.6f));
    CHECK(out.u == 0.6f);
    CHECK_FALSE(out.world.valid);
    CHECK(p.target() == vr_pointer::TARGET_HUD);
}

TEST_CASE("a click with a drifting hand is pressed and let go where the pull began") {
    Pointer p;
    p.update(onWorld(0.30f));
    CHECK(p.update(onWorld(0.30f, 0.2f)).worldHoldBegan);
    Output out = p.update(onWorld(0.32f, 1.0f, kLeft));
    CHECK(out.pressBegan);
    CHECK(out.buttons == kLeft);
    CHECK(out.u == 0.30f);
    CHECK(out.world.x == 300.0f);
    // let go at once
    out = p.update(onWorld(0.33f));
    CHECK(out.buttons == 0u);
    CHECK(out.u == 0.30f);
    CHECK(out.world.x == 300.0f);
    CHECK(p.update(onWorld(0.33f)).u == 0.33f);
}

TEST_CASE("a drag starts where the pull began and follows the ray to its end") {
    Pointer p;
    CHECK(p.update(onWorld(0.30f, 1.0f, kLeft)).u == 0.30f);
    // the alpha is still read where the ray was: a drag does not wait for it
    Input in = onWorld(0.50f, 1.0f, kLeft);
    in.worldAlphaX = 0.30f;
    Output out = p.update(in);
    CHECK(out.place == Output::MOVE);
    CHECK(out.u == 0.50f);
    out = p.update(onWorld(0.60f));
    CHECK(out.buttons == 0u);
    CHECK(out.u == 0.60f);
    CHECK(out.world.x == 600.0f);
}

TEST_CASE("a drag begun in the world goes on over the interface") {
    Pointer p;
    p.update(onWorld(0.30f, 1.0f, kLeft));
    const Output out = p.update(onHud(0.10f, 1.0f, kLeft));
    CHECK(p.target() == vr_pointer::TARGET_WORLD);
    CHECK(out.u == 0.90f);      // the world behind it
    CHECK(out.buttons == kLeft);
}

TEST_CASE("a press on the interface stays there, and never reaches the world") {
    Pointer p;
    p.update(onHud(0.60f, 1.0f, kLeft));
    Input off = onWorld(0.30f, 1.0f, kLeft);    // off the quad's edge
    Output out = p.update(off);
    CHECK(out.place == Output::STAY);
    CHECK(out.buttons == kLeft);
    CHECK_FALSE(out.world.valid);
    off.buttons = 0;
    off.pull = 0.0f;
    out = p.update(off);
    CHECK(out.place == Output::PARK);
    CHECK(out.buttons == 0u);
    CHECK_FALSE(out.world.valid);
}

TEST_CASE("the quad's see-through parts are the world, except with no eyes, when it is all there is") {
    Pointer p;
    Input in = onHud(0.60f);
    in.hudAlpha = 0.0f;
    CHECK(p.update(in).u == 0.90f);
    CHECK(p.target() == vr_pointer::TARGET_WORLD);
    in.quadIsAll = true;
    CHECK(p.update(in).u == 0.60f);
    CHECK(p.target() == vr_pointer::TARGET_HUD);
}

TEST_CASE("a pick under the game's panel, or not yet known to be clear, is not clickable") {
    Pointer p;
    Input under = onWorld(0.30f, 1.0f, kLeft);
    under.worldAlpha = 0.8f;
    CHECK(p.update(under).place == Output::PARK);
    CHECK_FALSE(p.clicking());
    CHECK(p.buttonHeld());
    Pointer q;
    Input unread = onWorld(0.30f, 1.0f, kLeft);
    unread.worldAlphaX = 0.70f;
    CHECK(q.update(unread).buttons == 0u);
}

TEST_CASE("a press on nothing does nothing until it is let go, wherever the ray goes") {
    Pointer p;
    CHECK(p.update(onSky(1.0f, kLeft)).pressBegan);
    Output out = p.update(onWorld(0.30f, 1.0f, kLeft));
    CHECK(out.place == Output::MOVE);
    CHECK(out.buttons == 0u);
    p.update(onWorld(0.30f));
    CHECK(p.update(onWorld(0.30f, 1.0f, kLeft)).buttons == kLeft);
}

TEST_CASE("the controller lost in mid-click: the cursor stays, and the release is where the click was") {
    Pointer p;
    p.update(onWorld(0.30f, 1.0f, kLeft));
    Output out = p.update(noPose(1.0f, kLeft));
    CHECK(out.place == Output::STAY);
    CHECK(out.buttons == kLeft);
    CHECK(out.world.x == 300.0f);
    out = p.update(noPose());
    CHECK(out.place == Output::PARK);
    CHECK(out.buttons == 0u);
    CHECK(out.world.x == 300.0f);
    // once only
    CHECK_FALSE(p.update(noPose()).world.valid);
}

TEST_CASE("a grip during a trigger's drag is a second button") {
    Pointer p;
    p.update(onWorld(0.30f, 1.0f, kLeft));
    CHECK(p.update(onWorld(0.30f, 1.0f, kLeft | kRight)).buttons == (kLeft | kRight));
    CHECK(p.update(onWorld(0.30f, 1.0f, kLeft)).buttons == kLeft);
}

TEST_CASE("the system menu takes the controllers: everything goes up, the click where it was") {
    Pointer p;
    p.update(onWorld(0.30f, 1.0f, kLeft));
    const Output out = p.release();
    CHECK(out.place == Output::PARK);
    CHECK(out.buttons == 0u);
    CHECK(out.world.x == 300.0f);
    CHECK_FALSE(p.buttonHeld());
    CHECK(p.target() == vr_pointer::TARGET_NONE);
    CHECK_FALSE(p.release().world.valid);
}

TEST_CASE("a trigger still down when a mission ends is no click in the next") {
    Pointer p;
    p.update(onWorld(0.30f, 1.0f, kLeft));
    p.missionOver();
    CHECK_FALSE(p.clicking());
    CHECK(p.update(onWorld(0.40f, 1.0f, kLeft)).buttons == 0u);
    p.update(onWorld(0.40f));
    CHECK(p.update(onWorld(0.40f, 1.0f, kLeft)).buttons == kLeft);
}

}
