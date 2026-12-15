#ifndef GOS_OVERLAY_H
#define GOS_OVERLAY_H

// A Dear ImGui screen over the game's interface (REMASTER-ALIGNMENT.md, item
// 17). One at a time, and modal: while it is open the mouse and keyboard are
// its own, and the game sees the buttons and keys up.
//
// It is drawn last into the window's frame, which in VR is the image on the
// interface panel, and it reads the pointer GameOS gives the game. So the
// mouse, a finger and a VR controller all work on it, and both renderers draw
// it, with nothing special for any of them.
//
// Its units: 600 high whatever the resolution, as wide as the game's screen
// is at that height (utils/overlay_layout.h); ImGui's DisplaySize says so.
namespace gos_overlay {

// Draws the open screen with ImGui calls, between NewFrame and Render, once
// for each frame the interface is drawn in. It may close or replace itself.
using Draw = void (*)(void* user);

// Opens a screen, in place of the one that is open. The game's main thread.
void open(Draw draw, void* user);
void close();
bool isOpen();

// GameOS's side:
// at each input sample, after the game's mouse and keyboard were updated
void sample();
// at the end of the frame, before the window is shown
void render();
// before the GL context goes
void shutdown();

} // namespace gos_overlay

#endif // GOS_OVERLAY_H
