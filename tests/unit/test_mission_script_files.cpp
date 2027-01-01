// tests/unit/test_mission_script_files.cpp: the script files a mission runs
// (code/mission_script_files.h), which players in a network game must share.

#include "doctest.h"

#include "ablenv.h"
#include "fuzz/fuzz_targets.h"
#include "mission_script_files.h"
#include "mod_scratch.h"
#include "paths.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

using mod_scratch::Scratch;
using mod_scratch::write;
using Names = std::vector<std::string>;

extern ModuleEntryPtr ModuleRegistry;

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

// what the compiler opens is what must match: the scan is a second reader of
// the same directives (languageDirective in ablscan.cpp)
TEST_CASE("the files are the ones the ABL compiler opens")
{
	const Scratch scratch(kFolder, {});
	const MissionFolder folder;
	write(kFolder + "map.fit", mission("main"));
	write(kFolder + "main.abl",
	      "module Main : integer;\n"
	      "\tconst\n"
	      "\t\t#include_ \"numbers.abi\"\n"
	      "//\t\t#include_ \"gone.abi\"\n"
	      "\t\t#INCLUDE_ \"More.abi\"\n"
	      "\t\t#include \"missionscript/whole.abi\"\n"
	      "\tcode\n"
	      "\t\treturn(ONE);\n"
	      "endmodule.\n");
	write(kFolder + "numbers.abi", "\t\tONE = 1;\n\t\t#include_ \"deep.abi\"\n");
	write(kFolder + "deep.abi", "\t\tTWO = 2;\n");
	write(kFolder + "more.abi", "\t\tTHREE = 3;\n");
	write(kFolder + "whole.abi", "\t\tFOUR = 4;\n");

	Names scanned = mc2::missionScriptFiles(kFolder + "map.fit");
	Names compiled;
	const long handle = ablTestCompileFile(scanned.at(0).c_str());
	REQUIRE(handle >= 0);
	for (long i = 0; i < ModuleRegistry[handle].numSourceFiles; i++)
		compiled.emplace_back(ModuleRegistry[handle].sourceFiles[i]);
	ablTestClose();
	CHECK(compiled.size() == 5);
	std::sort(scanned.begin(), scanned.end());
	std::sort(compiled.begin(), compiled.end());
	CHECK(scanned == compiled);
}

// An include is beside the file that names it, not beside the mission's script.
TEST_CASE("an include in a subfolder finds its own there, for both readers")
{
	const Scratch scratch(kFolder, {});
	const MissionFolder folder;
	write(kFolder + "map.fit", mission("main"));
	write(kFolder + "main.abl",
	      "module Main : integer;\n"
	      "\tconst\n"
	      "\t\t#include_ \"sub/a.abi\"\n"
	      "\tcode\n"
	      "\t\treturn(ONE);\n"
	      "endmodule.\n");
	write(kFolder + "sub/a.abi", "\t\tONE = 1;\n\t\t#include_ \"b.abi\"\n");
	write(kFolder + "sub/b.abi", "\t\tTWO = 2;\n");

	const Names wanted{ kFolder + "main.abl", kFolder + "sub/a.abi", kFolder + "sub/b.abi" };
	CHECK(mc2::missionScriptFiles(kFolder + "map.fit") == wanted);
	const long handle = ablTestCompileFile((kFolder + "main.abl").c_str());
	REQUIRE(handle >= 0);
	Names compiled;
	for (long i = 0; i < ModuleRegistry[handle].numSourceFiles; i++)
		compiled.emplace_back(ModuleRegistry[handle].sourceFiles[i]);
	ablTestClose();
	CHECK(compiled == wanted);
}

TEST_CASE("a name with its folder or extension already on it gets neither twice")
{
	const MissionFolder folder;
	CHECK(mc2::missionScriptPath("Main") == kFolder + "main.abl");
	CHECK(mc2::missionScriptPath("main.abl") == kFolder + "main.abl");
	CHECK(mc2::missionScriptPath("missionscript/main") == kFolder + "main.abl");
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
