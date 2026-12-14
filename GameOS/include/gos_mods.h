#ifndef GOS_MODS_H
#define GOS_MODS_H

#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Mod folders: mods/<id>/ in the game folder, read before the game folder
// itself for every read of a game file by relative path
// (planning/future-features/MOD-FORMAT.md). Writes are never redirected.

// Choose the layers: -mod <id> on the command line, else MC2_ACTIVE_MOD; then
// that mod's mod.json dependencies and MC2_MOD_DEPS. Logs the load order.
// false when the active mod asked for is not in mods/ (the run should stop:
// it would otherwise play the base game unnoticed). Call once, from the game
// folder, before any game file is read.
bool gos_ModsInit(int argc, char** argv);

// The active mod's id, "" when none.
const char* gos_ActiveModId();

// The path to open to read path: mods/<id>/<path> from the first layer that
// has it, else path unchanged. With no layers it touches nothing.
std::string gos_ResolveReadPath(const char* path);

// Where to write a cache derived from game files (binary shapes, terrain
// transition textures): with mods, mods/<top layer>/<path>, its folders made;
// without, path unchanged. Keeps a cache built from a mod's data out of the
// shared game folder.
std::string gos_CachePath(const char* path);

// The files ending in ext (any case) that the mod layers hold in the game
// folder's dir (mods/<id>/<dir>/), as names without ext, highest layer first;
// a name two layers hold comes twice. None without mods. For listings that
// should show what mods add; the files themselves read through the layers.
std::vector<std::string> gos_ModLayerFiles(std::string_view dir, std::string_view ext);

// The text of path in each mod layer that holds it, as (mod id, text),
// lowest priority first: for a file every mod adds to rather than replaces,
// such as data/config/game_rules.cfg. None without mods.
std::vector<std::pair<std::string, std::string>> gos_ModLayerTexts(std::string_view path);

#endif
