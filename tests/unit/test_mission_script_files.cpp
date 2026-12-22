// tests/unit/test_mission_script_files.cpp: the script files a mission runs
// (code/mission_script_files.h), which players in a network game must share.

#include "doctest.h"

#include "mission_script_files.h"
#include "mod_scratch.h"
#include "paths.h"

#include <cstring>
#include <string>
#include <vector>

using mod_scratch::Scratch;
using mod_scratch::write;
using Names = std::vector<std::string>;

namespace
{

const std::string kFolder = "missionscript/";

struct MissionFolder
{
	MissionFolder() : saved(missionPath) { std::strcpy(missionPath, kFolder.c_str()); }
	~MissionFolder() { std::strcpy(missionPath, saved.c_str()); }
	MissionFolder(const MissionFolder&) = delete;
	MissionFolder& operator=(const MissionFolder&) = delete;
	std::string saved;
};

std::string mission(const std::string& script)
{
	return "FITini\r\n[Script]\r\nst ScenarioScript = \"" + script + "\"\r\nFITend\r\n";
}

} // namespace

TEST_SUITE("MissionScriptFiles")
{

TEST_CASE("the script, then what it includes, each once")
{
	const Scratch scratch(kFolder, {});
	const MissionFolder folder;
	write(kFolder + "map.fit", mission("multiplayer"));
	write(kFolder + "multiplayer.abl",
	      "module multiplayer : integer;\r\n"
	      "\t#include_ \"misconst.abi\"\r\n"
	      "//\t#include_ \"old.abi\"\r\n"
	      "\t#INCLUDE_ \"sound.abi\"   ignored\r\n"
	      "\t#include \"data/other.abi\"\r\n"
	      "\t#include_ \"misconst.abi\"\r\n"
	      "\t#debug \"no.abi\"\r\n"
	      "endmodule.");
	write(kFolder + "sound.abi", "#include_ \"deep.abi\"\n#include_ \"sound.abi\"");
	CHECK(mc2::missionScriptFiles(kFolder + "map.fit") ==
	      Names{ kFolder + "multiplayer.abl", kFolder + "misconst.abi", kFolder + "sound.abi",
	             "data/other.abi", kFolder + "deep.abi" });
}

TEST_CASE("a missing script is still on the list, a missing mission has none")
{
	const Scratch scratch(kFolder, {});
	const MissionFolder folder;
	write(kFolder + "map.fit", mission("gone"));
	CHECK(mc2::missionScriptFiles(kFolder + "map.fit") == Names{ kFolder + "gone.abl" });
	write(kFolder + "none.fit", "FITini\r\n[Other]\r\nl X = 1\r\nFITend\r\n");
	CHECK(mc2::missionScriptFiles(kFolder + "none.fit").empty());
	CHECK(mc2::missionScriptFiles(kFolder + "missing.fit").empty());
}

TEST_CASE("odd include lines are left out, not read past")
{
	const Scratch scratch(kFolder, {});
	const MissionFolder folder;
	write(kFolder + "map.fit", mission("odd"));
	write(kFolder + "odd.abl", "#\n#include_\n#include_ \"\n#include_ \"open.abi\n#include_ \"\"\n#include_  \"two.abi\"\n#include_ \"a.abi\"");
	CHECK(mc2::missionScriptFiles(kFolder + "map.fit") == Names{ kFolder + "odd.abl", kFolder + "open.abi", kFolder + "a.abi" });
}

} // TEST_SUITE("MissionScriptFiles")
