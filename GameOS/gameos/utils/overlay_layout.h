#ifndef OVERLAY_LAYOUT_H
#define OVERLAY_LAYOUT_H

// How the overlay's units (gos_overlay.h) map onto the window. GL-, SDL- and
// ImGui-free for the unit tests.
//
// The overlay is kHeight units high whatever the resolution, and as wide as
// the game's screen is at that height, so a window is laid out once. The
// game's screen can be stretched over the window: in VR the window has the
// headset's shape and the panel showing it the game's. Across and down then
// have different scales, and the overlay is stretched as the game is.
namespace overlay_layout {

constexpr float kHeight = 600.0f;

struct Layout {
    float width = 0.0f;                     // the game's screen, in units; kHeight high
    float scaleX = 1.0f, scaleY = 1.0f;     // window pixels per unit
    float left = 0.0f, top = 0.0f;          // the game's screen in the window, pixels from the top left
    bool valid = false;                     // false: no window to draw in yet
};

// viewport: the game's screen in the window, as gos_GetWindowViewport gives
// it (x, y from the bottom left, width, height).
Layout make(int drawableWidth, int drawableHeight, const int viewport[4], int gameWidth, int gameHeight);

// Font pixels per unit: the larger scale, in quarter steps so that resizing a
// window does not rebuild the font every frame, from 1 to 4.
float fontDensity(const Layout& layout);

} // namespace overlay_layout

#endif // OVERLAY_LAYOUT_H
