#include "doctest.h"

#include "utils/mod_layers.h"
#include "gos_mods.h"
#include "Gates/gate.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

using mod_layers::Manifest;

namespace {

// dependencies of each mod, as their mod.json files would give them
struct DepTable {
    std::map<std::string, std::vector<std::string>> deps;
    std::vector<std::string> operator()(const std::string& id) const {
        auto it = deps.find(id);
        return it == deps.end() ? std::vector<std::string>() : it->second;
    }
};

}

TEST_SUITE("ModLayers") {

TEST_CASE("a remaster mod.json gives its id, name, version, type and dependencies") {
    Manifest m;
    std::string error;
    REQUIRE(mod_layers::parseManifest(
        "{\n"
        "  \"schema\": \"mc2-mod/1\",\n"
        "  \"id\": \"magic-gamesys-tweaks\",\n"
        "  \"name\": \"Magic Gamesys Tweaks\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"type\": \"assets\",\n"
        "  \"dependencies\": [],\n"
        "  \"description\": \"Game-system tuning via gamesys.fit\"\n"
        "}\n", m, error));
    CHECK(m.schema == "mc2-mod/1");
    CHECK(m.id == "magic-gamesys-tweaks");
    CHECK(m.name == "Magic Gamesys Tweaks");
    CHECK(m.version == "1.0.0");
    CHECK(m.type == "assets");
    CHECK(m.description == "Game-system tuning via gamesys.fit");
    CHECK(m.dependencies.empty());
}

TEST_CASE("dependencies keep their order") {
    Manifest m;
    std::string error;
    REQUIRE(mod_layers::parseManifest("{\"id\":\"c\",\"dependencies\":[\"b\", \"a\"]}", m, error));
    CHECK(m.dependencies == std::vector<std::string>{"b", "a"});
}

TEST_CASE("keys this port does not use are skipped, whatever their value") {
    Manifest m;
    std::string error;
    REQUIRE(mod_layers::parseManifest(
        "{\"capabilities\":[\"package_chassis\",{\"x\":[1,2]}],\"hidden\":true,\"radioGroup\":null,"
        "\"env\":{\"MC2_X\":\"1\",\"n\":{\"deep\":[\"]\"]}},\"order\":-1.5e3,"
        "\"id\":\"pack\",\"dependencies\":[\"core\"]}", m, error));
    CHECK(m.id == "pack");
    CHECK(m.dependencies == std::vector<std::string>{"core"});
}

TEST_CASE("escapes in strings are decoded") {
    Manifest m;
    std::string error;
    REQUIRE(mod_layers::parseManifest("{\"id\":\"x\",\"name\":\"A \\\"quoted\\\" \\\\ name\\/\\u0041\"}", m, error));
    CHECK(m.name == "A \"quoted\" \\ name/A");
}

TEST_CASE("a byte order mark and CRLF line ends are fine") {
    Manifest m;
    std::string error;
    REQUIRE(mod_layers::parseManifest("\xEF\xBB\xBF{\r\n\"id\": \"bom\"\r\n}\r\n", m, error));
    CHECK(m.id == "bom");
}

TEST_CASE("malformed manifests are refused with a reason") {
    Manifest m;
    std::string error;
    CHECK_FALSE(mod_layers::parseManifest("", m, error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(mod_layers::parseManifest("[\"id\"]", m, error));
    CHECK_FALSE(mod_layers::parseManifest("{\"id\":\"a\"", m, error));
    CHECK_FALSE(mod_layers::parseManifest("{\"id\":\"a\",}", m, error));
    CHECK_FALSE(mod_layers::parseManifest("{\"id\":\"a\"} trailing", m, error));
    CHECK_FALSE(mod_layers::parseManifest("{\"dependencies\":\"a\"}", m, error));
    CHECK_FALSE(mod_layers::parseManifest("{\"dependencies\":[1]}", m, error));
    CHECK_FALSE(mod_layers::parseManifest("{\"id\":\"unterminated}", m, error));
}

TEST_CASE("nesting too deep is refused, not a stack overflow") {
    Manifest m;
    std::string error;
    std::string deep = "{\"x\":" + std::string(10000, '[') + std::string(10000, ']') + "}";
    CHECK_FALSE(mod_layers::parseManifest(deep, m, error));
}

TEST_CASE("mod ids are lowercase tokens") {
    CHECK(mod_layers::validId("omnitech"));
    CHECK(mod_layers::validId("magic-brain-1.45"));
    CHECK(mod_layers::validId("a_b"));
    CHECK(mod_layers::validId("0x"));
    CHECK_FALSE(mod_layers::validId(""));
    CHECK_FALSE(mod_layers::validId("Omnitech"));
    CHECK_FALSE(mod_layers::validId("-x"));
    CHECK_FALSE(mod_layers::validId(".x"));
    CHECK_FALSE(mod_layers::validId("a/b"));
    CHECK_FALSE(mod_layers::validId(".."));
    CHECK_FALSE(mod_layers::validId("a b"));
}

TEST_CASE("an MC2_MOD_DEPS list splits on commas and semicolons, trimmed") {
    CHECK(mod_layers::splitList("a, b;c ;; ") == std::vector<std::string>{"a", "b", "c"});
    CHECK(mod_layers::splitList("").empty());
}

TEST_CASE("layer order: the active mod, then its dependencies, then MC2_MOD_DEPS") {
    DepTable t;
    t.deps["camp"] = {"units", "tweaks"};
    CHECK(mod_layers::layerOrder("camp", t, {"extra"}) ==
          std::vector<std::string>{"camp", "units", "tweaks", "extra"});
}

TEST_CASE("a dependency's own dependencies come right below it") {
    DepTable t;
    t.deps["camp"] = {"mco-compat", "tweaks"};
    t.deps["mco-compat"] = {"compat-core"};
    CHECK(mod_layers::layerOrder("camp", t, {}) ==
          std::vector<std::string>{"camp", "mco-compat", "compat-core", "tweaks"});
}

TEST_CASE("swapping a dependency moves each file to its own layer: a source may have no binary there") {
    const std::set<std::string> files = {
        "mods/first/data/tgl/atlas.ase", "mods/second/data/tgl/atlas.ase",
        "mods/first/data/tgl/atlas.tgl"
    };
    const auto exists = [&](const std::string& path) { return files.count(path) != 0; };
    DepTable t;
    t.deps["camp"] = {"first"};
    const auto first = mod_layers::layerOrder("camp", t, {});
    CHECK(mod_layers::resolve("data/tgl/atlas.ase", first, exists) == "mods/first/data/tgl/atlas.ase");
    CHECK(mod_layers::resolve("data/tgl/atlas.tgl", first, exists) == "mods/first/data/tgl/atlas.tgl");

    t.deps["camp"] = {"second"};
    const auto second = mod_layers::layerOrder("camp", t, {});
    CHECK(mod_layers::resolve("data/tgl/atlas.ase", second, exists) == "mods/second/data/tgl/atlas.ase");
    CHECK(mod_layers::resolve("data/tgl/atlas.tgl", second, exists) == "data/tgl/atlas.tgl");
}

TEST_CASE("a shared dependency ends below every mod that needs it") {
    DepTable t;
    t.deps["camp"] = {"core", "units"};
    t.deps["units"] = {"core"};
    // core was listed first, but units needs it, so it moves below units
    CHECK(mod_layers::layerOrder("camp", t, {}) ==
          std::vector<std::string>{"camp", "units", "core"});
}

TEST_CASE("duplicates are dropped and the active mod is never its own layer twice") {
    DepTable t;
    t.deps["camp"] = {"a", "a", "camp"};
    CHECK(mod_layers::layerOrder("camp", t, {"a", "camp", "b"}) ==
          std::vector<std::string>{"camp", "a", "b"});
}

TEST_CASE("a dependency cycle ends") {
    DepTable t;
    t.deps["camp"] = {"a"};
    t.deps["a"] = {"b"};
    t.deps["b"] = {"a"};
    std::vector<std::string> order = mod_layers::layerOrder("camp", t, {});
    CHECK(order.front() == "camp");
    CHECK(std::set<std::string>(order.begin(), order.end()) == std::set<std::string>{"camp", "a", "b"});
    CHECK(order.size() == 3);
}

TEST_CASE("no active mod: MC2_MOD_DEPS still mounts, over the base game") {
    DepTable t;
    t.deps["units"] = {"core"};
    CHECK(mod_layers::layerOrder("", t, {"units"}) == std::vector<std::string>{"units", "core"});
    CHECK(mod_layers::layerOrder("", t, {}).empty());
}

TEST_CASE("ids that are not valid tokens are left out of the order") {
    DepTable t;
    t.deps["camp"] = {"../evil", "ok", "Bad"};
    CHECK(mod_layers::layerOrder("camp", t, {"/abs"}) == std::vector<std::string>{"camp", "ok"});
}

TEST_CASE("only relative paths inside the game folder are layered") {
    std::string n;
    CHECK(mod_layers::layerable("data/missions/gamesys.fit", n));
    CHECK(n == "data/missions/gamesys.fit");
    CHECK(mod_layers::layerable("./art.fst", n));
    CHECK(n == "art.fst");
    CHECK(mod_layers::layerable("data\\missions\\x.abx", n));
    CHECK(n == "data/missions/x.abx");
    CHECK(mod_layers::layerable("data//objects/./a.csv", n));
    CHECK(n == "data/objects/a.csv");
    CHECK_FALSE(mod_layers::layerable("", n));
    CHECK_FALSE(mod_layers::layerable("/etc/passwd", n));
    CHECK_FALSE(mod_layers::layerable("C:/x/y", n));
    CHECK_FALSE(mod_layers::layerable("c:x", n));
    CHECK_FALSE(mod_layers::layerable("\\\\server\\share", n));
    CHECK_FALSE(mod_layers::layerable("../mc2srcdata/x", n));
    CHECK_FALSE(mod_layers::layerable("data/../../x", n));
    CHECK_FALSE(mod_layers::layerable("mods/omnitech/data/x", n));   // already a layer's own path
}

TEST_CASE("the player's own files never come from a mod") {
    std::string n;
    CHECK_FALSE(mod_layers::layerable("options.cfg", n));
    CHECK_FALSE(mod_layers::layerable("Options.CFG", n));
    CHECK_FALSE(mod_layers::layerable("system.cfg", n));
    CHECK_FALSE(mod_layers::layerable("data/savegame/game1.fit", n));
    CHECK_FALSE(mod_layers::layerable("data/SaveGame/x", n));
    CHECK(mod_layers::layerable("prefs.cfg", n));          // a mod's texture sizes
    CHECK(mod_layers::layerable("mc2res.dll", n));         // a mod's string table
    CHECK(mod_layers::layerable("data/savegamex.fit", n));
}

TEST_CASE("resolve: the first layer holding the file wins, else the path is unchanged") {
    std::set<std::string> disk = {"mods/camp/data/missions/m1.fit", "mods/core/data/missions/m1.fit",
                                  "mods/core/art.fst", "data/missions/m2.fit"};
    auto exists = [&](const std::string& p) { return disk.count(p) != 0; };
    std::vector<std::string> layers = {"camp", "core"};
    CHECK(mod_layers::resolve("data/missions/m1.fit", layers, exists) == "mods/camp/data/missions/m1.fit");
    CHECK(mod_layers::resolve("art.fst", layers, exists) == "mods/core/art.fst");
    CHECK(mod_layers::resolve("data/missions/m2.fit", layers, exists) == "data/missions/m2.fit");
    CHECK(mod_layers::resolve("data\\missions\\m1.fit", layers, exists) == "mods/camp/data/missions/m1.fit");
    // a path that is not layered is returned exactly as given
    CHECK(mod_layers::resolve("options.cfg", layers, exists) == "options.cfg");
    CHECK(mod_layers::resolve("/abs/x", layers, exists) == "/abs/x");
    // no layers: nothing is looked up
    int calls = 0;
    auto counting = [&](const std::string&) { ++calls; return true; };
    CHECK(mod_layers::resolve("data/x", {}, counting) == "data/x");
    CHECK(calls == 0);
}

TEST_CASE("a folder as each layer holds it, for listings") {
    std::vector<std::string> layers = {"camp", "core"};
    CHECK(mod_layers::layerDirs("data/campaign/", layers) ==
          std::vector<std::string>{"mods/camp/data/campaign/", "mods/core/data/campaign/"});
    CHECK(mod_layers::layerDirs("./data/campaign", layers) ==
          std::vector<std::string>{"mods/camp/data/campaign/", "mods/core/data/campaign/"});
    CHECK(mod_layers::layerDirs("data/campaign/", {}).empty());
    CHECK(mod_layers::layerDirs("data/savegame/", layers).empty());
    CHECK(mod_layers::layerDirs("data/savegame", layers).empty());
    CHECK(mod_layers::layerDirs("mods", layers).empty());
    CHECK(mod_layers::layerDirs("/abs/", layers).empty());
}

TEST_CASE("a file name's stem when it has the extension, in any case") {
    CHECK(mod_layers::stemWithExtension("thorin.fit", ".fit") == "thorin");
    CHECK(mod_layers::stemWithExtension("Clan Wars.FIT", ".fit") == "Clan Wars");
    CHECK(mod_layers::stemWithExtension(".fit", ".fit").empty());
    CHECK(mod_layers::stemWithExtension("thorin.fitx", ".fit").empty());
    CHECK(mod_layers::stemWithExtension("thorin.abl", ".fit").empty());
    CHECK(mod_layers::stemWithExtension("thorin", "").empty());
}

TEST_CASE("a cache made from one file goes to the layer that file is read from") {
    const std::vector<std::string> layers = {"camp", "core"};
    const std::set<std::string> disk = {"mods/core/data/tgl/atlas.ase", "mods/camp/data/tgl/fox.ase", "data/tgl/hut.ase"};
    const auto exists = [&](const std::string& p) { return disk.count(p) != 0; };
    CHECK(mod_layers::cachePathBeside("data/tgl/atlas.tgl", "data/tgl/atlas.ase", layers, exists) == "mods/core/data/tgl/atlas.tgl");
    CHECK(mod_layers::cachePathBeside("data\\tgl\\fox.tgl", "data\\tgl\\fox.ase", layers, exists) == "mods/camp/data/tgl/fox.tgl");
    CHECK(mod_layers::cachePathBeside("data/tgl/hut.tgl", "data/tgl/hut.ase", layers, exists) == "data/tgl/hut.tgl");
    CHECK(mod_layers::cachePathBeside("data/tgl/atlas.tgl", "data/tgl/atlas.ase", {}, exists) == "data/tgl/atlas.tgl");
    CHECK(mod_layers::cachePathBeside("/abs/x.tgl", "data/tgl/atlas.ase", layers, exists) == "/abs/x.tgl");
}

TEST_CASE("a game's layers, whichever game runs, for the picker's campaign list") {
    if (mc2::gate::isSet<"MC2_ACTIVE_MOD">() || mc2::gate::isSet<"MC2_MOD_DEPS">())
        return;   // the run's own mods would be read instead
    namespace fs = std::filesystem;
    for (const char* mod : {"mltest", "mlcore"})
        fs::create_directories(fs::path("mods") / mod);
    // mlgone is not there: it is left out
    std::ofstream(fs::path("mods") / "mltest" / "mod.json") << "{\"id\": \"mltest\", \"dependencies\": [\"mlgone\", \"mlcore\"]}";

    char prog[] = "mc2";
    char* noMods[] = {prog};
    REQUIRE(gos_ModsInit(1, noMods));
    CHECK(gos_ModLayersOf("mltest") == std::vector<std::string>{"mltest", "mlcore"});
    CHECK(gos_ModLayersOf("mlcore") == std::vector<std::string>{"mlcore"});
    CHECK(gos_ModLayersOf("").empty());
    CHECK(gos_ModLayersOf("../x").empty());
    CHECK(std::string(gos_ActiveModId()).empty());   // asking changes nothing

    fs::remove_all(fs::path("mods") / "mlcore");
    std::error_code ec;
    fs::remove_all(fs::path("mods") / "mltest", ec);
    fs::remove(fs::path("mods"), ec);   // only when empty
}

}
