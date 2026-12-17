// Mod layers at run time: reads mod.json files and checks which layer has a
// file. The rules are in utils/mod_layers.cpp (unit tested).
#include "gos_mods.h"

#include "utils/mod_layers.h"
#include "utils/mod_picker.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <utility>
#ifdef PLATFORM_WINDOWS
#include <direct.h>
#endif
#include <vector>
#include "Gates/gate_cold.h"
#include "utils/mc2log.h"

namespace {

std::string g_active;
std::vector<std::string> g_layers;   // highest priority first; empty: no mods
bool g_chosenAtLaunch = false;       // by -mod or MC2_ACTIVE_MOD
bool g_restart = false;
std::vector<std::string> g_args;     // this run's command line

bool isFile(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG;
}

bool isDir(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
}

bool readText(const std::string& path, std::string& out)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    out.clear();
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0 && out.size() < (1u << 20))
        out.append(buf, n);
    fclose(f);
    return true;
}

// a mod's manifest; no mod.json: the folder name as id, no dependencies
mod_layers::Manifest manifestOf(const std::string& id)
{
    mod_layers::Manifest m;
    std::string text, error;
    const std::string path = "mods/" + id + "/mod.json";
    if (!readText(path, text)) {
        m.id = id;
        return m;
    }
    if (!mod_layers::parseManifest(text, m, error)) {
        MC2_EVENT_NOVER(Assets, "mod", "{}: {}; read as a mod with no dependencies", path, error);
        m = mod_layers::Manifest();
        m.id = id;
        return m;
    }
    if (m.id != id)
        MC2_EVENT_NOVER(Assets, "mod", "{} names its id \"{}\": the folder name \"{}\" is used", path, m.id, id);
    if (!m.schema.empty() && m.schema != "mc2-mod/1")
        MC2_EVENT_NOVER(Assets, "mod", "{}: unknown schema \"{}\", read as mc2-mod/1", path, m.schema);
    return m;
}

}

bool gos_ModsInit(int argc, char** argv)
{
    g_active.clear();
    g_layers.clear();
    g_args.assign(argv, argv + argc);

    std::string active;
    if (const char* env = mc2::gate::raw<"MC2_ACTIVE_MOD">())
        active = env;
    for (int i = 1; i + 1 < argc; ++i)
        if (strcmp(argv[i], "-mod") == 0)
            active = argv[i + 1];
    g_chosenAtLaunch = !active.empty();
    // the main menu's MODS choice; a mod since removed plays the base game
    // (an app that cannot start at all would be worse)
    std::string options;
    if (active.empty() && readText("options.cfg", options)) {
        const std::string saved = mod_picker::optionsActiveMod(options);
        if (!saved.empty() && mod_layers::validId(saved) && isDir("mods/" + saved))
            active = saved;
        else if (!saved.empty())
            MC2_EVENT_NOVER(Assets, "mod", "options.cfg chooses \"{}\", which is not a folder in mods/: playing the base game",
                        saved.c_str());
    }
    const char* envDeps = mc2::gate::raw<"MC2_MOD_DEPS">();
    const std::vector<std::string> extra = mod_layers::splitList(envDeps ? envDeps : "");
    if (active.empty() && extra.empty())
        return true;   // the base game, as without mods

    if (!active.empty()) {
        if (!mod_layers::validId(active)) {
            MC2_EVENT_NOVER(Assets, "mod", "\"{}\" is not a mod id (lowercase letters, digits, '.', '_', '-')", active);
            return false;
        }
        if (!isDir("mods/" + active)) {
            MC2_EVENT_NOVER(Assets, "mod", "no mods/{}/ folder in the game folder", active);
            return false;
        }
    }

    const std::vector<std::string> order = mod_layers::layerOrder(
        active, [](const std::string& id) { return manifestOf(id).dependencies; }, extra);
    for (const std::string& id : order) {
        if (!isDir("mods/" + id)) {
            MC2_EVENT_NOVER(Assets, "mod", "dependency '{}' not found in mods/, skipped", id);
            continue;
        }
        g_layers.push_back(id);
    }
    g_active = active;

    std::string line = "base";
    for (size_t i = g_layers.size(); i-- > 0;)
        line += " < " + g_layers[i];
    MC2_EVENT_NOVER_OUT(Assets, "mod", "load order (lowest to highest priority): {}", line);
    if (!active.empty()) {
        const mod_layers::Manifest m = manifestOf(active);
        std::string about = active;
        if (!m.name.empty())
            about += " (" + m.name + (m.version.empty() ? "" : " " + m.version) + ")";
        MC2_EVENT_NOVER_OUT(Assets, "mod", "active: {}", about);
    }
    fflush(stdout);
    return true;
}

const char* gos_ActiveModId()
{
    return g_active.c_str();
}

bool gos_ModChosenAtLaunch()
{
    return g_chosenAtLaunch;
}

const char* gos_ModLaunchNote()
{
#ifdef __ANDROID__
    return "mc2args.txt chooses the game (-mod): take it out there to choose here.";
#else
    return "The command line chooses the game (-mod): start without it to choose here.";
#endif
}

std::vector<gosModEntry> gos_ModEntries(std::string_view stockLabel)
{
    std::vector<mod_picker::Folder> folders;
    std::error_code ec;
    for (std::filesystem::directory_iterator it("mods", ec), end; !ec && it != end; it.increment(ec)) {
        try {
            std::error_code entryError;
            if (!it->is_directory(entryError))
                continue;
            const std::string name = it->path().filename().string();
            if (mod_layers::validId(name))
                folders.push_back({ name, manifestOf(name) });
        } catch (const std::exception&) {
            // a name the narrow encoding cannot hold (Windows): not a mod id
        }
    }
    return mod_picker::entries(folders, stockLabel);
}

bool gos_ModsOffered()
{
    return mod_picker::hasGames(gos_ModEntries(""));
}

std::string gos_SaveDir(std::string_view userDir)
{
    const std::string dir = mod_picker::saveDir(userDir.empty() ? "." : userDir, g_active);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);   // the game says so if a save fails
    return dir;
}

void gos_RequestRestart()
{
    g_restart = true;
}

bool gos_RestartRequested()
{
    return g_restart;
}

std::vector<std::string> gos_RestartArgs()
{
    return mod_picker::restartArgs(g_args);
}

std::string gos_ResolveReadPath(const char* path)
{
    if (!path)
        return std::string();
    return mod_layers::resolve(path, g_layers, isFile);
}

int gos_ReadLayer(std::string_view path)
{
    return mod_layers::layerOf(path, g_layers, isFile);
}

std::vector<std::string> gos_ModLayerFiles(std::string_view dir, std::string_view ext)
{
    std::vector<std::string> out;
    for (const std::string& layerDir : mod_layers::layerDirs(dir, g_layers)) {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(layerDir, ec), end; !ec && it != end; it.increment(ec)) {
            try {
                std::error_code entryError;   // one bad entry does not end the listing
                if (!it->is_regular_file(entryError))
                    continue;
                const std::string stem = mod_layers::stemWithExtension(it->path().filename().string(), ext);
                if (!stem.empty())
                    out.push_back(stem);
            } catch (const std::exception&) {
                // a name the narrow encoding cannot hold (Windows): not one of ours
            }
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> gos_ModLayerTexts(std::string_view path)
{
    std::vector<std::pair<std::string, std::string>> out;
    std::string norm;
    if (!mod_layers::layerable(std::string(path), norm))
        return out;
    for (auto it = g_layers.rbegin(); it != g_layers.rend(); ++it) {
        std::string text;
        if (readText((std::filesystem::path("mods") / *it / norm).generic_string(), text))
            out.emplace_back(*it, std::move(text));
    }
    return out;
}

std::string gos_CachePath(const char* path)
{
    if (!path)
        return std::string();
    const std::string out = mod_layers::cachePath(path, g_layers);
    if (out == path)
        return out;
    // make the folders: mods/<id>/ exists, those below it may not
    for (size_t i = out.find('/', 5); i != std::string::npos; i = out.find('/', i + 1)) {
        const std::string dir = out.substr(0, i);
        if (isDir(dir))
            continue;
#ifdef PLATFORM_WINDOWS
        _mkdir(dir.c_str());
#else
        mkdir(dir.c_str(), 0755);
#endif
    }
    return out;
}
