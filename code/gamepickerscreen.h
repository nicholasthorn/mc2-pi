// code/gamepickerscreen.h
//
// The main menu's MODS window: the games (stock and those in mods/), and for
// the picked one its campaigns, on the ImGui overlay
// (GameOS/gameos/gos_overlay.h). What PLAY means is code/game_picker.h; the
// spec is planning/future-features/OPTIONS-AND-PICKER.md.
#pragma once

#include "game_picker.h"
#include "gos_mods.h"

#include <string_view>
#include <vector>

namespace game_picker_screen {

// PLAY, with the window closed. Not called for a cancel.
using Accept = void (*)(void* user, const mc2::game_picker::Choice& choice);

void open(Accept accept, void* user);
// Closes it as Cancel does; nothing when it is not open.
void close();
bool isOpen();

// For -uismoke, which has no pointer: a click on a game, on a campaign of the
// picked game, and on PLAY (false when it is off, or there is no such line).
bool pickGame(std::string_view id);
bool pickCampaign(std::string_view file);
bool play();
const std::vector<gosModEntry>& games();

}  // namespace game_picker_screen
