#ifndef GOS_INPUT_H
#define GOS_INPUT_H

#include "utils/pointer_latch.h"

union SDL_Event;

namespace input {

enum KeyState {
    KS_FREE = 0, // in not pressed state
    KS_PRESSED, // just pressed
    KS_HELD,    // in pressed state 
    KS_RELEASED // just released
};

// takes KeyboardInfo::last_state_'s bytes too
inline bool isDown(int state) { return state == KS_PRESSED || state == KS_HELD; }

struct MouseInfo {
    MouseInfo();

    static const int NUM_BUTTONS = 5;
    float x_;
    float y_;
    float rel_x_;
    float rel_y_;
    float wheel_vert_;
    float wheel_hor_;
    KeyState button_state_[NUM_BUTTONS];
    // the virtual pointer's: what it was over in the world, at x_, y_
    PointerWorldPoint world_;
};

struct KeyboardInfo {
    KeyboardInfo();
    bool key_pressed_;
    bool key_released_;
    uint32_t first_pressed_;
    uint8_t last_state_[512];
};

const MouseInfo* getMouseInfo();
const KeyboardInfo* getKeyboardInfo();

void handleMouseMotion(const SDL_Event* event);
void handleMouseButton(const SDL_Event* event);
void handleMouseWheel(const SDL_Event* event);
void beginUpdateMouseState();
void updateMouseState();
// -bench: cursor held at (x, y), no motion or wheel
void pinMouse(float x, float y);

void handleKeyEvent(const SDL_Event* event);
void updateKeyboardState();

// VR controllers (gos_xr) and the touch screen (gos_touch), one at a time,
// stand in for the mouse and keyboard: a pointer in
// drawable pixels with the buttons held (bit 0 left, 1 middle, 2 right, as
// gos_GetMouseInfo reports them), and keys held by SDL scancode.
// updateMouseState and updateKeyboardState put them over SDL's own state.
// A press that starts and ends between two samples still counts once, where it
// was made. world: what the pointer is over there, when that is the battle.
void setVirtualPointer(float x, float y, uint32_t buttons, const PointerWorldPoint& world = PointerWorldPoint());
// moves an active pointer (the game placing the cursor), buttons as they are;
// false when there is none, and SDL's mouse is the cursor
bool moveVirtualPointer(float x, float y, const PointerWorldPoint& world = PointerWorldPoint());
// drops the pointer's clicks the game has not sampled yet: their mission is over
void discardPendingClicks();
// the pointer is off the interface: the cursor stays, the buttons go up
void clearVirtualPointer();
void setVirtualKey(int scancode, bool down);
// the screen keyboard (gos_screen_keyboard) took this sample's press of a
// mouse button: the game sees the button up. Called after updateMouseState,
// on every sample until the button is let go.
void hideButton(int index);
// the overlay (gos_overlay) has the mouse and keyboard: the game sees every
// button and key up and no wheel, the cursor where it is. Called after
// updateMouseState and updateKeyboardState.
void hideAll();
// virtual wheel steps, added to the mouse's own at the next
// updateMouseState: positive is the wheel turned up
void addVirtualWheel(float steps);
// how many times the game has read the keyboard (updateKeyboardState), so a
// key pressed for it can be held until it has been seen
uint32_t keyboardSamples();

void resetKeypress();

}

#endif //GOS_INPUT_H
