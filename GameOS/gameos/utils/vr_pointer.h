#ifndef VR_POINTER_H
#define VR_POINTER_H

// What a pointing controller is on, and what the game's mouse makes of it: the
// interface on the quad, the world, or nothing; which presses count; and where a
// click or a drag stays. gos_xr says what the headset sees each frame (Input) and
// moves the mouse as it is told (Output). No OpenXR or GL here, so the sequences a
// player makes can be unit tested.

#include <cstdint>

#include "pointer_latch.h"
#include "vr_controls.h"

namespace vr_pointer {

// The interface (where the quad's alpha shows something drawn), the world
// (through the quad's see-through parts, or beside it), or no controller pose.
enum Target { TARGET_NONE, TARGET_HUD, TARGET_WORLD };

// the window's alpha above which the quad shows interface
const float kInterfaceAlpha = 0.1f;
// how near (on the game's screen, 0 to 1) the alpha's reading must be to the
// world pick for it to count
const float kAlphaNear = 0.01f;

struct Input {
    bool located = false;           // the controller has a pose
    bool onQuad = false;            // its ray meets the quad, at hudU, hudV
    float hudU = 0.0f, hudV = 0.0f;
    float hudAlpha = 1.0f;          // the window's alpha there
    bool quadIsAll = false;         // no eyes: the quad is the whole game, the world included

    // the game's world pick: where on its screen (0 to 1), and in its world
    bool worldValid = false;
    float worldX = 0.0f, worldY = 0.0f;
    PointerWorldPoint worldPoint;
    // the window's alpha at a world pick, and where that was read: a frame or
    // two behind
    float worldAlpha = 0.0f;
    float worldAlphaX = -1.0f, worldAlphaY = -1.0f;

    float pull = 0.0f;              // the trigger or the grip, whichever is further
    uint32_t buttons = 0;           // held, as mouse button bits
    bool cameraMoves = false;       // the player moves the camera (vr_controls::holdForClick)
};

struct Output {
    enum Place {
        MOVE,   // the cursor goes to u, v (0 to 1 across the game's screen)
        STAY,   // dragged off its target: it stays where it was
        PARK    // nothing to point at: it stays, with no buttons
    };
    Place place = PARK;
    float u = 0.0f, v = 0.0f;
    uint32_t buttons = 0;
    PointerWorldPoint world;        // what the cursor is over, when that is the world
    bool pressBegan = false;        // the first button went down, on a target or not
    bool worldHoldBegan = false;    // a click hold started on the world
};

class Pointer {
public:
    Output update(const Input& in);

    // The controllers are gone (the system menu, the session's end): everything
    // up. What was pressed is let go where it was.
    Output release();
    // The other hand points now.
    void changeHand() { hold_ = vr_controls::ClickHold(); }
    // The mission is over: a click under way goes with it, and a button still
    // down does nothing until it is let go.
    void missionOver();

    Target target() const { return target_; }
    const vr_controls::ClickHold& hold() const { return hold_; }
    // a button is down, whether or not it had something to click
    bool buttonHeld() const { return held_ != 0; }
    // a button is down that the game sees
    bool clicking() const { return (held_ & ~ignored_) != 0; }

private:
    Output park();

    Target target_ = TARGET_NONE;
    Target pressTarget_ = TARGET_NONE;  // kept while a button is held
    vr_controls::ClickHold hold_;
    uint32_t held_ = 0;
    uint32_t ignored_ = 0;              // pressed with no target, not yet let go
    bool pressed_ = false;              // a button went down with the pointer on a target
    PointerWorldPoint world_;           // what the cursor is over
};

}  // namespace vr_pointer

#endif  // VR_POINTER_H
