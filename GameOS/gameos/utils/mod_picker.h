#ifndef MOD_PICKER_H
#define MOD_PICKER_H

#include "mod_layers.h"

#include <string>
#include <string_view>
#include <vector>

// Choosing the game a run plays: stock or one of the mods in mods/
// (planning/future-features/QUEST-ONE-APP.md). The pure part: the choice
// saved in options.cfg, the games the main menu's MODS list offers, the
// arguments of the restart into another game, and where each game keeps its
// saves. GL- and SDL-free for the unit tests; gos_mods.cpp does the IO.
namespace mod_picker {

// ActiveMod in an options.cfg's text (st ActiveMod = "<id>"); empty when it
// is missing, empty, unterminated or the remaster's "-" for none. Not checked
// against validId: the caller does that and says so.
std::string optionsActiveMod(std::string_view optionsText);

// A folder in mods/, with its mod.json when it has one that parsed.
struct Folder {
    std::string name;
    bool hasManifest = false;
    mod_layers::Manifest manifest;
};

// A line of the MODS list. id "" is stock.
struct Entry {
    std::string id;
    std::string label;
    std::string description;
    std::string version;
};

// The games to offer: stock (stockLabel) first, then each folder that is a
// game, sorted by label with case ignored. Not a game: a folder whose name is
// not validId, and a mod.json of type "dependency" (a layer other mods need).
// The label is the manifest's name, else the folder name.
std::vector<Entry> entries(const std::vector<Folder>& folders, std::string_view stockLabel);

// Whether the list offers anything but stock (the MODS button is shown then).
bool hasGames(const std::vector<Entry>& list);

// The command line of the restart into the game saved in options.cfg: the
// same, without what belongs to this run and not to the install: "-mod <id>"
// (which would win over the choice), "-mission <name>" and the network
// session's flags (-nethost, -netlisten, -netjoin, -netcall, -netlobby) with
// their values. args[0], the program, is kept as it is.
std::vector<std::string> restartArgs(const std::vector<std::string>& args);

// One argument of that command line as _spawnv must get it on Windows,
// which joins them with spaces: quoted when it holds a space, a tab or a
// quote, with backslashes and quotes escaped so the C runtime reads back the
// same string.
std::string spawnArgument(std::string_view arg);

// A game's save folder under the user folder, ending in '/' and written
// with '/': <user>/savegame/ for stock, <user>/mods/<id>/savegame/ for a mod.
std::string saveDir(std::string_view userDir, std::string_view activeMod);

}

#endif
