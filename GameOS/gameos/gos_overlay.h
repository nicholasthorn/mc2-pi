#ifndef GOS_OVERLAY_H
#define GOS_OVERLAY_H

// A Dear ImGui screen over the game's interface (REMASTER-ALIGNMENT.md, item
// 17). One at a time, and modal: while it is open the mouse and keyboard are
// its own, and the game sees the buttons and keys up. It still sees where the
// cursor is, so whoever opens a screen stops updating the menu under it, or
// its buttons light up and sound as the cursor passes.
//
// It is drawn last into the window's frame, which in VR is the image on the
// interface panel, and it reads the pointer GameOS gives the game. So the
// mouse, a finger and a VR controller all work on it, and both renderers draw
// it, with nothing special for any of them.
//
// Its units: 600 high whatever the resolution, as wide as the game's screen
// is at that height (utils/overlay_layout.h); ImGui's DisplaySize says so.
namespace gos_overlay {

// The open screen's ImGui calls, run once in every game step right after the
// game's own logic, so it may do what the game's screens do: change settings,
// close itself or open another. It is drawn at the end of the frame.
// No text entry yet: nothing feeds ImGui characters or the screen keyboard, so
// a slider needs ImGuiSliderFlags_NoInput, or Enter makes it an edit box.
using Draw = void (*)(void* user);

// Opens a screen, in place of the one that is open. The game's main thread.
void open(Draw draw, void* user);
void close();
bool isOpen();
// Is this the open screen? Another may have taken its place.
bool isOpen(Draw draw);

// GameOS's side:
// at each input sample, after the game's mouse and keyboard were updated
void sample();
// after the game's logic, in each game step: runs the open screen
void update();
// at the end of the frame, before the window is shown: draws what it left
void render();
// before the GL context goes
void shutdown();
// MC2_OVERLAY_TEST=1: the test screen (gos_overlay_test.cpp)
void openTest();

} // namespace gos_overlay

#endif // GOS_OVERLAY_H
