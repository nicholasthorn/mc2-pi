// code/gamerulesscreen.h
//
// The GAME RULES screen: an ImGui window over the options screen
// (GameOS/gameos/gos_overlay.h) that edits a copy of some rules. What it shows
// and its buttons do is code/game_rules_page.h; the spec is
// planning/future-features/GAME-RULES.md.
#pragma once

#include "game_rules.h"

#include <string>

namespace game_rules_screen {

// What the rules are for, said at the top of the screen.
enum class Scope { NewGames, Campaign, SoloMission };

struct Setup {
    mc2::rules::GameRules rules;        // what it starts from
    mc2::rules::GameRules defaults;     // DEFAULTS: stock, or what the mods make it
    Scope scope = Scope::NewGames;
    mc2::rules::StockBands bands;       // the game data's weapon ranges
    std::string magicUnavailable;       // why Magic's AI cannot run, empty when it can
};

// OK: the rules as the player left them. Not called for a cancel.
using Accept = void (*)(void* user, const mc2::rules::GameRules& rules);

void open(const Setup& setup, Accept accept, void* user);
// Closes it as Cancel does; nothing when it is not open.
void close();
bool isOpen();

// The screen's buttons and tabs, for -uismoke, which has no pointer. Does
// nothing when the screen is not open.
enum class Button { Ok, Cancel, Defaults, Preset, TabRules, TabAdvanced, TabRanges };
void press(Button button);

}  // namespace game_rules_screen
