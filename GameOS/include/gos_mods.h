#ifndef GOS_MODS_H
#define GOS_MODS_H

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <utils/mod_picker.h>

// Mod folders: mods/<id>/ in the game folder, read before the game folder
// itself for every read of a game file by relative path
// (planning/future-features/MOD-FORMAT.md). Writes are never redirected.

// Choose the layers: -mod <id> on the command line, else MC2_ACTIVE_MOD,
// else ActiveMod in options.cfg (the main menu's MODS choice,
// planning/future-features/QUEST-ONE-APP.md); then that mod's mod.json
// dependencies and MC2_MOD_DEPS. Logs the load order. false when the active
// mod asked for by -mod or MC2_ACTIVE_MOD is not in mods/ (the run should
// stop: it would otherwise play the base game unnoticed); a saved choice
// whose folder is gone plays the base game. Call once, from the game folder,
// before any game file is read.
bool gos_ModsInit(int argc, char** argv);

// The active mod's id, "" when none.
const char* gos_ActiveModId();

// Whether -mod or MC2_ACTIVE_MOD chose this run's game, rather than
// options.cfg: a choice saved there does not take while they are given.
bool gos_ModChosenAtLaunch();

// What the MODS list says while a launch choice holds: where to take it out
// (mc2args.txt on Android, the command line elsewhere).
const char* gos_ModLaunchNote();

// A game the main menu's MODS list offers; id "" is the base game.
using gosModEntry = mod_picker::Entry;

// The games in mods/ (utils/mod_picker.h), the base game first under
// stockLabel.
std::vector<gosModEntry> gos_ModEntries(std::string_view stockLabel);

// Whether that list offers more than the base game (the MODS button shows).
bool gos_ModsOffered();

// The folder for this run's saves under the user folder, made if missing:
// <user>/savegame/ with no active mod, <user>/mods/<id>/savegame/ with one,
// so each game lists and resumes only its own saves. Ends in '/'.
std::string gos_SaveDir(std::string_view userDir);

// Ask for the app to start again once the game has quit, so that the game
// now saved in options.cfg is the one bound (mods bind once, at start).
void gos_RequestRestart();
bool gos_RestartRequested();

// The command line of that restart: this run's, without its -mod, -mission
// and network flags (mod_picker::restartArgs).
std::vector<std::string> gos_RestartArgs();

// The path to open to read path: mods/<id>/<path> from the first layer that
// has it, else path unchanged. With no layers it touches nothing.
std::string gos_ResolveReadPath(const char* path);

// The mod layer path would be read from: 1 for the lowest, up to the number of
// layers for the active mod; 0 when no layer has it (the game folder's then).
int gos_ReadLayer(std::string_view path);

// Where to write a cache derived from many game files (terrain transition
// textures): with mods, mods/<top layer>/<path>, its folders made;
// without, path unchanged. Keeps a cache built from a mod's data out of the
// shared game folder.
std::string gos_CachePath(const char* path);

// Where to write a cache made from one source file (a binary shape from its
// .ase): in the layer the source is read from, or the game folder.
std::string gos_CachePathBeside(std::string_view path, std::string_view source);

// The mod layers, highest priority first, as they would be in a run of the
// game id ("" is the base game): the picker looks into games that are not
// running (code/campaigncatalog.h).
std::vector<std::string> gos_ModLayersOf(std::string_view id);

// The text of path in each mod layer that holds it, as (mod id, text),
// lowest priority first: for a file every mod adds to rather than replaces,
// such as data/config/game_rules.cfg. None without mods.
std::vector<std::pair<std::string, std::string>> gos_ModLayerTexts(std::string_view path);

#endif
