#ifndef MOD_LAYERS_H
#define MOD_LAYERS_H

#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Mod folders, mods/<id>/ in the game folder, each with a mod.json in the
// Vulkan remaster's "mc2-mod/1" schema, read before the game folder itself
// (planning/future-features/MOD-FORMAT.md). The pure part: the manifest,
// the order of the layers and which path a read resolves to. GL- and
// SDL-free for the unit tests; gos_mods.cpp does the IO.
namespace mod_layers {

struct Manifest {
    std::string schema;        // "mc2-mod/1"
    std::string id;
    std::string name;
    std::string version;
    std::string type;          // "assets", "campaign" or "dependency"
    std::string description;
    std::vector<std::string> dependencies;   // highest priority first
};

// A mod.json: a JSON object. The keys above are read when they are strings
// (dependencies: an array of strings); every other key is skipped whatever
// its value. false, with a reason in error, for text that is not one JSON
// object or gives one of those keys a value of the wrong kind.
bool parseManifest(const std::string& text, Manifest& out, std::string& error);

// s in lower case (ASCII), for names compared with case ignored.
std::string lower(std::string s);

// A mod id: [a-z0-9][a-z0-9._-]* (the remaster's rule), so an id is always
// one folder name inside mods/.
bool validId(const std::string& id);

// MC2_MOD_DEPS: ids separated by commas or semicolons, trimmed, empty ones
// dropped.
std::vector<std::string> splitList(const std::string& list);

using DepsOf = std::function<std::vector<std::string>(const std::string& id)>;

// The mods to read, highest priority first: the active mod (none when
// empty), then its dependencies and the envDeps (MC2_MOD_DEPS) after them,
// each mod's own dependencies right below it. A dependency always ends below
// every mod that needs it; a cycle ends. Duplicates and ids that are not
// validId are left out.
std::vector<std::string> layerOrder(const std::string& active, const DepsOf& depsOf,
                                    const std::vector<std::string>& envDeps);

// Whether a read of this path may come from a mod; norm is the path with '/'
// separators and no "." or empty parts. Only relative paths inside the game
// folder are, and never the player's own files: options.cfg, system.cfg and
// data/savegame/.
bool layerable(const std::string& path, std::string& norm);

// The layer a read of path goes to: the number of layers for the first one,
// down to 1 for the last; 0 when exists() finds it in none.
int layerOf(std::string_view path, const std::vector<std::string>& layers,
            const std::function<bool(const std::string&)>& exists);

// The path to open for a read of path: mods/<id>/<path> for the first layer
// where exists() finds it, else path unchanged. With no layers exists() is
// never called.
std::string resolve(const std::string& path, const std::vector<std::string>& layers,
                    const std::function<bool(const std::string&)>& exists);

// Where to write a cache the game derives from what it read (binary shapes,
// terrain transition textures): mods/<top layer>/<path>, so a cache made in a
// run with mods stays with them and is read first next time, and a run
// without them never sees it. path unchanged when there are no layers or it
// is not layerable.
std::string cachePath(const std::string& path, const std::vector<std::string>& layers);

// The same for a cache made from one source file: in the layer the source is
// read from, so it goes with its source when the mods change. path unchanged
// when the source is the game folder's own.
std::string cachePathBeside(std::string_view path, std::string_view source, const std::vector<std::string>& layers,
                            const std::function<bool(const std::string&)>& exists);

// A folder of the game folder as each layer holds it, highest first, each
// ending in '/': mods/<id>/<dir>/. For listings that should show what the
// mods add (the campaign list). Empty when there are no layers or dir is not
// layerable.
std::vector<std::string> layerDirs(std::string_view dir, const std::vector<std::string>& layers);

// name without ext when it ends in ext (any case) and has something before
// it, else empty: stemWithExtension("Thorin.FIT", ".fit") is "Thorin".
std::string stemWithExtension(std::string_view name, std::string_view ext);

}

#endif
