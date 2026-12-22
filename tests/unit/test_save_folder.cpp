// tests/unit/test_save_folder.cpp: a name is lowered to find a game file, but
// never the player's folder in front of a save's (mclib/paths.h, foldedPart).

#include "doctest.h"

#include "cident.h"
#include "file.h"
#include "mod_scratch.h"
#include "paths.h"

#include <cstdio>
#include <filesystem>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

namespace
{

const std::string kFolder = "SaveFolderTest/";

// savePath for one test
class SaveFolder
{
public:
	explicit SaveFolder(const std::string& folder) : before(savePath) { set(folder); }
	~SaveFolder() { set(before); }
	SaveFolder(const SaveFolder&) = delete;
	SaveFolder& operator=(const SaveFolder&) = delete;

private:
	static void set(const std::string& folder) { std::snprintf(savePath, sizeof(savePath), "%s", folder.c_str()); }
	std::string before;
};

std::string pathOf(const char* folder, const char* name, bool asWritten = false)
{
	const FullPathFileName path(folder, name, ".fit", asWritten);
	return static_cast<const char*>(path);
}

} // namespace

TEST_SUITE("SaveFolder")
{

TEST_CASE("a save's path keeps the folder's spelling, and its name's if asked")
{
	const SaveFolder folder("/home/Nick/savegame/");
	CHECK(pathOf(savePath, "After_Mission_mc2_01") == "/home/Nick/savegame/after_mission_mc2_01.fit");
	CHECK(pathOf(savePath, "Save 1", true) == "/home/Nick/savegame/Save 1.fit");
	// any other folder is the game's: lower case
	CHECK(pathOf("Data/Missions/", "Mission01") == "data/missions/mission01.fit");
	CHECK(pathOf("/home/Nick/", "Mission01") == "/home/nick/mission01.fit");
}

TEST_CASE("with no save folder set, the whole path is lowered")
{
	const SaveFolder folder("");
	CHECK(pathOf("Data/Missions/", "Mission01") == "data/missions/mission01.fit");
}

TEST_CASE("the game's own save is written in a folder with capitals, over an older one")
{
	const mod_scratch::Scratch scratch(kFolder, {});
	const SaveFolder folder(kFolder);
	mod_scratch::write(kFolder + "aftergame.fit", "an older save");

	for (const std::string& name : { pathOf(savePath, "AfterGame"), kFolder + "AfterGame.fit" })
	{
		CAPTURE(name);
		File written;
		REQUIRE(written.create(name.c_str()) == NO_ERR);
		char text[] = "new";
		written.write(reinterpret_cast<MemoryPtr>(text), 3);
		written.close();
		CHECK(std::distance(fs::directory_iterator(kFolder), fs::directory_iterator()) == 1);

		File read;
		REQUIRE(read.open(name.c_str()) == NO_ERR);
		CHECK(read.getLength() == 3);
		read.close();
		CHECK(fileExists(name.c_str()) == FILE_ON_DISK);
	}
}

} // TEST_SUITE("SaveFolder")
