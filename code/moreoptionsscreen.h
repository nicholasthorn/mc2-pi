// code/moreoptionsscreen.h
//
// The MORE OPTIONS window: an ImGui window over the options screen
// (GameOS/gameos/gos_overlay.h) that edits a copy of the settings the screen
// has no control for. What it shows is code/more_options.h; the spec is
// planning/future-features/OPTIONS-AND-PICKER.md.
#pragma once

#include "more_options.h"

namespace more_options_screen {

struct Setup {
    mc2::more_options::Settings settings;   // what it starts from
    mc2::more_options::Settings defaults;   // DEFAULTS
    mc2::more_options::Device device;
};

// OK: the settings as the player left them. Not called for a cancel.
using Accept = void (*)(void* user, const mc2::more_options::Settings& settings);

void open(const Setup& setup, Accept accept, void* user);
// Closes it as Cancel does; nothing when it is not open.
void close();
bool isOpen();

// The window's buttons, for -uismoke, which has no pointer. Does nothing when
// the window is not open.
enum class Button { Ok, Cancel, Defaults };
void press(Button button);

}  // namespace more_options_screen
