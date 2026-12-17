// code/overlay_widgets.h
//
// What the ImGui screens over the game's interface (GameOS/gameos/gos_overlay.h)
// have in common: their look, and controls large enough for a finger or a VR
// controller's pointer. Call from a screen's draw function.
#pragma once

#include "imgui.h"

#include <optional>
#include <string_view>

namespace overlay_widgets {

constexpr float kRowHeight = 30.0f;
constexpr float kButtonHeight = 34.0f;
constexpr float kButtonWidth = 150.0f;

// The one window of a screen, in the middle, at most maxWidth wide and maxHeight
// high. End it with endWindow.
void beginWindow(std::string_view title, float maxWidth, float maxHeight = 600.0f);
void endWindow();

// A settings window's rows, which scroll, with room under them for its footer.
void beginRows();
void endRows();

// The footer: a help line (a few words on the row pointed at), then CANCEL
// (or Escape), DEFAULTS and, if named, one more on the left, OK on the right.
enum class Footer { None, Ok, Cancel, Defaults, Extra };
Footer footer(std::string_view help, std::string_view extra = {});

// Its ends, for a window with a footer of its own: CANCEL (or Escape), and a
// button on the same line at the right.
bool cancelButton();
bool rightButton(std::string_view text);

constexpr float kLabelWidth = 190.0f;   // where a row's control starts
constexpr float kSliderWidth = 350.0f;

// The last control drawn: is the pointer, or the keyboard's frame, on it? A
// slider being dragged keeps the pointer, whatever it passes over.
bool onLastItem();

// A label, lit when changed is true (not the value it is by default).
void label(std::string_view text, bool changed);

// A slider on notches (code/slider_notches.h), 0 to last, showing text: one to
// an ImGui ID. The notch it was moved to, if it was.
std::optional<int> notchSlider(int notch, int last, std::string_view text, float width);

// A button that is lit when chosen, one of a group.
bool choiceButton(std::string_view text, bool chosen, float width);

}  // namespace overlay_widgets
