// tests/unit/test_netfiles.cpp: the files the players of a network game must
// share (code/netfiles.h). The list's order and the hash go over the network,
// so both are pinned: a change to either needs a new protocol version.

#include "doctest.h"

#include "mod_scratch.h"
#include "netfiles.h"
#include "netwire.h"
#include "paths.h"

#include <cstring>
#include <string>
#include <vector>

using mod_scratch::Scratch;
using mod_scratch::write;
using Names = std::vector<std::string>;

namespace
{

const std::string kFolder = "netfiles/";

struct Folders
{
	Folders() : missions(missionPath), objects(objectPath)
	{
		std::strcpy(missionPath, kFolder.c_str());
		std::strcpy(objectPath, kFolder.c_str());
	}
	~Folders()
	{
		std::strcpy(missionPath, missions.c_str());
		std::strcpy(objectPath, objects.c_str());
	}
	Folders(const Folders&) = delete;
	Folders& operator=(const Folders&) = delete;
	std::string missions, objects;
};

uint32_t hashOf(const std::string& text)
{
	return netwire::hashBytes(netwire::HASH_START, text.data(), text.size());
}

} // namespace

TEST_SUITE("NetFiles")
{

TEST_CASE("a mission's files: settings, script and its includes, then the terrain")
{
	const Scratch scratch(kFolder, {});
	const Folders folders;
	write(kFolder + "map.fit", "FITini\r\n[Script]\r\nst ScenarioScript = \"brain\"\r\nFITend\r\n");
	write(kFolder + "brain.abl", "#include_ \"more.abi\"\n");
	CHECK(netfiles::missionFiles("Map") == Names{ kFolder + "map.fit", kFolder + "brain.abl", kFolder + "more.abi", kFolder + "map.pak" });
	CHECK(netfiles::missionFiles("gone") == Names{ kFolder + "gone.fit", kFolder + "gone.pak" });
}

TEST_CASE("the whole list: the mission's, units, rules, then the mech bay's tables")
{
	const Scratch scratch(kFolder, {});
	const Folders folders;
	write(kFolder + "gamesys.fit", "x");
	CHECK(netfiles::gameFiles("", "parts.csv", "pilots.csv", "units.csv") ==
	      Names{ kFolder + "object2.pak", kFolder + "gamesys.fit", "parts.csv", "pilots.csv", "units.csv" });
	CHECK(netfiles::gameFiles("map", "parts.csv", "pilots.csv", "units.csv") ==
	      Names{ kFolder + "map.fit", kFolder + "map.pak", kFolder + "object2.pak", kFolder + "gamesys.fit", "parts.csv", "pilots.csv", "units.csv" });
}

TEST_CASE("the hash runs on from file to file, and a missing one counts")
{
	const Scratch scratch(kFolder, {});
	write(kFolder + "a.fit", "abc");
	write(kFolder + "empty.fit", "");
	write(kFolder + "b.fit", "de");
	const netfiles::Check all = netfiles::check({ kFolder + "a.fit", kFolder + "gone.fit", kFolder + "empty.fit", kFolder + "b.fit" });
	CHECK(all.hash == hashOf("abcnonede"));
	CHECK(all.size == 5);
	REQUIRE(all.files.size() == 4);
	CHECK(all.files[0].hash == hashOf("abc"));
	CHECK(all.files[3].hash == hashOf("de"));
	CHECK(all.files[2].found);
	CHECK_FALSE(all.files[1].found);
	CHECK(netfiles::check({}).hash == netwire::HASH_START);
}

TEST_CASE("the log's line tells a missing file from an empty one")
{
	netfiles::File file;
	file.path = "data/x.fit";
	CHECK(netfiles::describe(file) == "data/x.fit: missing");
	file.found = true;
	file.size = 3;
	file.hash = 0xAB;
	CHECK(netfiles::describe(file) == "data/x.fit: 000000ab 3 bytes");
}

} // TEST_SUITE("NetFiles")
