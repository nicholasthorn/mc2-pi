#include "doctest.h"

#include "utils/mod_picker.h"

#include <string>
#include <vector>

using mod_picker::Folder;
using mod_picker::Entry;

namespace {

Folder folder(const std::string& name, const std::string& type, const std::string& label = "",
              const std::string& description = "", const std::string& version = "")
{
    Folder f;
    f.name = name;
    f.hasManifest = true;
    f.manifest.id = name;
    f.manifest.type = type;
    f.manifest.name = label;
    f.manifest.description = description;
    f.manifest.version = version;
    return f;
}

Folder bare(const std::string& name)
{
    Folder f;
    f.name = name;
    return f;
}

std::vector<std::string> ids(const std::vector<Entry>& entries)
{
    std::vector<std::string> out;
    for (const Entry& e : entries)
        out.push_back(e.id);
    return out;
}

}

TEST_SUITE("ModPicker") {

TEST_CASE("options.cfg: ActiveMod is read from its st line") {
    const std::string cfg =
        "FITini\r\n\r\n[MechCommander2]\r\nl MusicVolume = 128\r\n"
        "st ActiveMod = \"omnitech\"\r\nst PlayerName0 = \"\"\r\n";
    CHECK(mod_picker::optionsActiveMod(cfg) == "omnitech");
}

TEST_CASE("options.cfg: none when the key is missing, empty or the remaster's \"-\"") {
    CHECK(mod_picker::optionsActiveMod("FITini\n[MechCommander2]\nl MusicVolume = 128\n").empty());
    CHECK(mod_picker::optionsActiveMod("st ActiveMod = \"\"\n").empty());
    CHECK(mod_picker::optionsActiveMod("st ActiveMod = \"-\"\n").empty());
    CHECK(mod_picker::optionsActiveMod("").empty());
}

TEST_CASE("options.cfg: spacing and an unterminated value") {
    CHECK(mod_picker::optionsActiveMod("st   ActiveMod=\"mc2x\"\n") == "mc2x");
    CHECK(mod_picker::optionsActiveMod("\tst ActiveMod = \"mc2x\"") == "mc2x");
    CHECK(mod_picker::optionsActiveMod("st ActiveMod = \"mc2x\n").empty());
}

TEST_CASE("options.cfg: other keys that start alike, and other types, are not it") {
    CHECK(mod_picker::optionsActiveMod("st ActiveModDeps = \"x\"\n").empty());
    CHECK(mod_picker::optionsActiveMod("st NotActiveMod = \"x\"\n").empty());
    CHECK(mod_picker::optionsActiveMod("l ActiveMod = 3\n").empty());
    CHECK(mod_picker::optionsActiveMod("st ActiveModDeps = \"x\"\nst ActiveMod = \"y\"\n") == "y");
}

TEST_CASE("the list: stock first, then games sorted by label, case ignored") {
    const std::vector<Entry> list = mod_picker::entries(
        { folder("omnitech", "campaign", "MechCommander Omnitech"),
          folder("mc2x", "campaign", "wolfman-MC2X"),
          folder("brain", "assets", "magic Brain") },
        "MechCommander 2");
    REQUIRE(list.size() == 4);
    CHECK(list[0].id == "");
    CHECK(list[0].label == "MechCommander 2");
    CHECK(ids(list) == std::vector<std::string>{ "", "brain", "omnitech", "mc2x" });
}

TEST_CASE("the list: dependencies are not games, and bad folder names are left out") {
    const std::vector<Entry> list = mod_picker::entries(
        { folder("shared-art", "dependency"), folder("Omnitech", "campaign"), bare("ok_one"),
          folder("mco", "campaign") },
        "Stock");
    CHECK(ids(list) == std::vector<std::string>{ "", "mco", "ok_one" });
}

TEST_CASE("the list: a folder with no mod.json is a game named after its folder") {
    const std::vector<Entry> list = mod_picker::entries({ bare("thorin") }, "Stock");
    REQUIRE(list.size() == 2);
    CHECK(list[1].id == "thorin");
    CHECK(list[1].label == "thorin");
}

TEST_CASE("the list: the label falls back to the folder name; description and version kept") {
    const std::vector<Entry> list = mod_picker::entries(
        { folder("mc2x", "campaign", "", "REAP3 and Dark Gray", "R70") }, "Stock");
    REQUIRE(list.size() == 2);
    CHECK(list[1].label == "mc2x");
    CHECK(list[1].description == "REAP3 and Dark Gray");
    CHECK(list[1].version == "R70");
}

TEST_CASE("the list: an unknown type still lists, as the manifest reader logs it") {
    CHECK(ids(mod_picker::entries({ folder("odd", "total-conversion") }, "Stock")) ==
          std::vector<std::string>{ "", "odd" });
}

TEST_CASE("the list: no mods gives stock alone") {
    CHECK(mod_picker::entries({}, "Stock").size() == 1);
    CHECK_FALSE(mod_picker::hasGames(mod_picker::entries({}, "Stock")));
    CHECK(mod_picker::hasGames(mod_picker::entries({ bare("x") }, "Stock")));
    CHECK_FALSE(mod_picker::hasGames(mod_picker::entries({ folder("d", "dependency") }, "Stock")));
}

TEST_CASE("restart arguments drop -mod and its id, keep everything else") {
    CHECK(mod_picker::restartArgs({ "./mc2", "-mod", "omnitech", "-window" }) ==
          std::vector<std::string>{ "./mc2", "-window" });
    CHECK(mod_picker::restartArgs({ "./mc2", "-mod", "a", "-mod", "b" }) ==
          std::vector<std::string>{ "./mc2" });
    CHECK(mod_picker::restartArgs({ "mc2" }) == std::vector<std::string>{ "mc2" });
    // a -mod with nothing after it is dropped too
    CHECK(mod_picker::restartArgs({ "mc2", "-x", "-mod" }) == std::vector<std::string>{ "mc2", "-x" });
    // the program name is never taken for a flag
    CHECK(mod_picker::restartArgs({ "-mod", "-window" }) == std::vector<std::string>{ "-mod", "-window" });
}

TEST_CASE("restart arguments drop the run's mission and network session, keep the install's") {
    // a mission or a network game of the old run would start again in the new game
    CHECK(mod_picker::restartArgs({ "./mc2", "-datapath", "/g", "-mission", "mc2_01", "-stereo" }) ==
          std::vector<std::string>{ "./mc2", "-datapath", "/g", "-stereo" });
    CHECK(mod_picker::restartArgs({ "mc2", "-netjoin", "lan", "-netcall", "10.0.0.2", "-netlobby" }) ==
          std::vector<std::string>{ "mc2" });
    // -nethost and -netlisten take a number only when one follows
    CHECK(mod_picker::restartArgs({ "mc2", "-nethost", "2", "-netlisten", "-log" }) ==
          std::vector<std::string>{ "mc2", "-log" });
    CHECK(mod_picker::restartArgs({ "mc2", "-netlisten", "27015", "-nethost", "-log" }) ==
          std::vector<std::string>{ "mc2", "-log" });
    // the game reads flags with case ignored
    CHECK(mod_picker::restartArgs({ "mc2", "-MISSION", "x", "-Mod", "y" }) == std::vector<std::string>{ "mc2" });
}

TEST_CASE("an argument for _spawnv reads back as itself (the C runtime's rules)") {
    CHECK(mod_picker::spawnArgument("-stereo") == "-stereo");
    CHECK(mod_picker::spawnArgument("C:\\MC2\\mc2.exe") == "C:\\MC2\\mc2.exe");
    CHECK(mod_picker::spawnArgument("D:\\My Games") == "\"D:\\My Games\"");
    // backslashes before the closing quote are doubled, or they would escape it
    CHECK(mod_picker::spawnArgument("D:\\My Games\\") == "\"D:\\My Games\\\\\"");
    // a quote inside is escaped, with the backslashes before it doubled
    CHECK(mod_picker::spawnArgument("a\"b") == "\"a\\\"b\"");
    CHECK(mod_picker::spawnArgument("a\\\"b") == "\"a\\\\\\\"b\"");
    CHECK(mod_picker::spawnArgument("") == "\"\"");
}

TEST_CASE("save folders: stock keeps savegame/, a mod gets mods/<id>/savegame/") {
    CHECK(mod_picker::saveDir("/home/p/.mechcommander2", "") == "/home/p/.mechcommander2/savegame/");
    CHECK(mod_picker::saveDir("/home/p/.mechcommander2", "omnitech") ==
          "/home/p/.mechcommander2/mods/omnitech/savegame/");
}

TEST_CASE("save folders: a trailing separator on the user folder is not doubled") {
    CHECK(mod_picker::saveDir("/u/", "mc2x") == "/u/mods/mc2x/savegame/");
#ifdef _WIN32
    // written with '/' on Windows too
    CHECK(mod_picker::saveDir("C:\\Users\\p\\.mechcommander2\\", "") == "C:/Users/p/.mechcommander2/savegame/");
#endif
}

}
