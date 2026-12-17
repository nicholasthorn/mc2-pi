// code/game_picker.h
//
// What PLAY does in the game and campaign picker (code/gamepickerscreen.cpp),
// apart from drawing it.
#pragma once

#include <string>
#include <string_view>

namespace mc2::game_picker {

// What the player picked: a game (a mod's id, "" for stock) and one of its
// campaigns (its file name, "" for the main menu).
struct Choice {
    std::string game;
    std::string campaign;
};

enum class Outcome {
    Close,      // the running game's main menu: the window was all there was to leave
    Start,      // a campaign of the running game, at once
    Restart,    // another game: mods bind when the app starts
    Refuse,     // another game, while the command line fixes this one
};

inline Outcome outcome(const Choice& choice, std::string_view running, bool fixedAtLaunch) {
    if (choice.game != running) return fixedAtLaunch ? Outcome::Refuse : Outcome::Restart;
    return choice.campaign.empty() ? Outcome::Close : Outcome::Start;
}

}  // namespace mc2::game_picker
