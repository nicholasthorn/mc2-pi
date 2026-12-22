#include "vr_pointer.h"

#include <cmath>

namespace vr_pointer {

Output Pointer::park()
{
    Output out;
    // letting go off its target still lets go of what was pressed
    if(pressed_)
        out.world = world_;
    pressed_ = false;
    return out;
}

Output Pointer::release()
{
    const Output out = park();
    *this = Pointer();
    return out;
}

void Pointer::missionOver()
{
    world_ = PointerWorldPoint();
    hold_ = vr_controls::ClickHold();
    ignored_ |= held_;
    pressed_ = false;
}

Output Pointer::update(const Input& in)
{
    Target target = !in.located ? TARGET_NONE
            : (in.onQuad && (in.quadIsAll || in.hudAlpha > kInterfaceAlpha)) ? TARGET_HUD : TARGET_WORLD;
    // a press stays with what it started on until it is let go
    if(held_ && pressTarget_ != TARGET_NONE)
        target = pressTarget_;
    if(target != target_)
        hold_ = vr_controls::ClickHold();
    target_ = target;

    bool valid = target == TARGET_HUD && in.onQuad;
    float u = in.hudU, v = in.hudV;
    // the world pick, where the window's alpha read there says no interface
    // covers it on the game's screen (the click would go to the panel). The
    // alpha comes a frame or two late: until it is read near this point, the
    // pick is not clickable. A press held on the world (a drag) follows the
    // pick without it (vr_controls::worldPickUsable), and so does a pull
    // whose click hold started there: the hold began on a checked point and
    // the click goes to it, while the hand's wobble moves the live pick. That
    // pull may already be a drag (moved past the hold) before the trigger is
    // far enough down to press: a sweep started on a checked point too
    const bool alphaHere = std::fabs(in.worldX - in.worldAlphaX) < kAlphaNear
            && std::fabs(in.worldY - in.worldAlphaY) < kAlphaNear;
    const bool heldOnWorld = target == TARGET_WORLD
            && ((pressed_ && pressTarget_ == TARGET_WORLD) || hold_.holding || hold_.dragging);
    if(target == TARGET_WORLD
            && vr_controls::worldPickUsable(in.worldValid, alphaHere, in.worldAlpha, kInterfaceAlpha, heldOnWorld)) {
        u = in.worldX;
        v = in.worldY;
        valid = true;
    }

    // the pointer stays still through a click (pulling a trigger moves the
    // hand, and the game takes a press that moves for a drag)
    PointerWorldPoint world = target == TARGET_WORLD ? in.worldPoint : PointerWorldPoint();
    const bool wasHolding = hold_.holding;
    if(valid)
        vr_controls::holdForClick(hold_, in.pull, u, v, world, in.cameraMoves);
    else if(!pressed_)
        hold_ = vr_controls::ClickHold();
    const bool worldHoldBegan = hold_.holding && !wasHolding && target == TARGET_WORLD;

    // a button pressed with nothing to click stays ignored until it is let
    // go: else sweeping onto a target with the trigger held would click there
    if(!valid && !pressed_)
        ignored_ |= in.buttons & ~held_;
    ignored_ &= in.buttons;
    const bool pressBegan = in.buttons && !held_;
    if(pressBegan)
        pressTarget_ = valid ? target : TARGET_NONE;
    else if(!in.buttons)
        pressTarget_ = TARGET_NONE;
    held_ = in.buttons;

    Output out;
    const uint32_t buttons = in.buttons & ~ignored_;
    if(valid) {
        out.place = Output::MOVE;
        out.u = u;
        out.v = v;
        out.buttons = buttons;
        out.world = world_ = world;
        pressed_ = buttons != 0;
    } else if(pressed_ && buttons) {
        out.place = Output::STAY;
        out.buttons = buttons;
        out.world = world_;
    } else {
        out = park();
    }
    out.pressBegan = pressBegan;
    out.worldHoldBegan = worldHoldBegan;
    return out;
}

}  // namespace vr_pointer
