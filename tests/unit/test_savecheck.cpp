// tests/unit/test_savecheck.cpp
//
// An in-mission save is checked whole before the running mission goes
// (code/savecheck.h). The save here is the smallest Mission::save could
// write: a 2 x 2 map, one pilot, one building. Each case breaks one thing.
#include "doctest.h"

#include "savecheck.h"

#include <bldng.h>
#include <comndr.h>
#include <inifile.h>
#include <mech.h>
#include <move.h>
#include <abl.h>
#include <objmgr.h>
#include <packet.h>
#include <team.h>
#include <warrior.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

using mc2::save::Install;
using mc2::save::MissionSettings;

namespace {

using Bytes = std::vector<unsigned char>;
using Packets = std::vector<Bytes>;

const char* const kSave = "savecheck_scratch.ims";

template <class T>
Bytes bytesOf(const T& value)
{
	Bytes out(sizeof(T));
	std::memcpy(out.data(), static_cast<const void*>(&value), sizeof(T));
	return out;
}

Bytes textOf(const char* text)
{
	return Bytes(text, text + std::strlen(text) + 1);
}

Bytes missionFit(const char* without = "")
{
	const char* path = "savecheck_scratch.fit";
	{
		FitIniFile out;
		REQUIRE(out.create(path) == NO_ERR);
		out.writeBlock("MissionSettings");
		if (std::strcmp(without, "MissionName") != 0)
			out.writeIdString("MissionName", "mc2_01");
		out.writeIdFloat("TimeLimit", -1.0f);
		out.writeIdLong("ResourcePoints", 7000);
		out.writeIdUChar("scenarioTuneNum", 3);
		if (std::strcmp(without, "Music") != 0)
			out.writeIdLong("Music", 7);
		out.writeIdLong("OperationId", 1);
		out.writeIdLong("MissionId", 2);
		out.writeIdLong("ABLScriptHandle", 5);
		out.writeIdBoolean("Active", true);
		out.writeIdFloat("ActualTime", 12.5f);
		out.writeIdFloat("RunningTime", 11.5f);
		if (std::strcmp(without, "ScenarioTime") != 0)
			out.writeIdFloat("ScenarioTime", 10.5f);
		if (std::strcmp(without, "HeldTime") != 0)
			out.writeIdFloat("HeldTime", 4.0f);
		out.writeIdFloat("DropZoneX", 1.0f);
		out.writeIdFloat("DropZoneY", 2.0f);
		out.writeIdFloat("DropZoneZ", 3.0f);
		out.writeBlock("Parts");
		out.writeIdULong("NumParts", 0);
		out.writeBlock("Objectives Version");
		out.writeIdLong("Version", 3);
		out.writeBlock("Script");
		out.writeIdString("ScenarioScript", "mc2_01");
		out.close();
	}
	Bytes bytes;
	{
		std::ifstream in(path, std::ios::binary);
		bytes.assign(std::istreambuf_iterator<char>(in), {});
	}
	std::remove(path);
	return bytes;
}

// One area and no doors: the two scratch doors have two spare links a side.
void addGlobalMap(Packets& save)
{
	const int32_t links = NUM_DOOR_OFFSETS * 2 * NUM_EXTRA_DOOR_LINKS;
	for (int32_t value : {GLOBALMAP_VERSION_NUMBER, 2, 2, SECTOR_DIM, 1, 1, 1, 0, 0, links})
		save.push_back(bytesOf(value));
	save.push_back(Bytes(4 * sizeof(short)));
	save.push_back(Bytes(sizeof(GlobalMapArea)));
	save.push_back(Bytes(NUM_DOOR_OFFSETS * sizeof(GlobalMapDoor)));
	for (int side = 0; side < NUM_DOOR_OFFSETS * 2; ++side)
		save.push_back(Bytes(NUM_EXTRA_DOOR_LINKS * sizeof(DoorLink)));
}

Bytes scriptState()
{
	Bytes out;
	for (int32_t count : {1, 2, 2})
		for (unsigned char byte : bytesOf(count))
			out.push_back(byte);
	for (const char* name : {"data/missions/orders.abx", "data/missions/mc2_01.abl"})
		for (unsigned char byte : textOf(name))
			out.push_back(byte);
	for (unsigned char byte : bytesOf(ABL_ENV_MARK))
		out.push_back(byte);
	out.push_back(1);
	return out;
}

// Where the parts of validSave start.
struct Places { size_t movement, scripts, pilots, teams, objects, commanders, logistics; };

Packets validSave(Places* places = nullptr)
{
	Places at{};
	Packets save{textOf("Version 1"), textOf("campaign"), missionFit()};
	at.movement = save.size();
	for (int32_t value : {2, 2, 0})
		save.push_back(bytesOf(value));
	save.push_back(Bytes(4 * sizeof(MapCell)));
	for (int map = 0; map < 3; ++map)
		addGlobalMap(save);
	save.push_back(bytesOf(int32_t{0}));
	save.push_back(bytesOf(int32_t{0}));

	at.scripts = save.size();
	save.push_back(scriptState());

	at.pilots = save.size();
	StaticMechWarriorData pilots{};
	pilots.numWarriors = 1;
	save.push_back(bytesOf(pilots));
	save.push_back(Bytes(sizeof(MechWarriorData)));

	at.teams = save.size();
	TeamStaticData teams{};
	teams.numTeams = 2;
	save.push_back(bytesOf(teams));
	save.push_back(Bytes(sizeof(TeamData)));
	save.push_back(Bytes(sizeof(TeamData)));

	at.objects = save.size();
	ObjectManagerData objects{};
	objects.numBuildings = 1;
	objects.numLights = 1;		// its slot stays empty
	save.push_back(bytesOf(objects));
	save.push_back({});			// handle 0 is no object
	Bytes building(sizeof(BuildingData));
	const int32_t type = 210;
	std::memcpy(building.data(), &type, sizeof(type));
	save.push_back(building);
	save.push_back({});
	save.push_back(Bytes(3 * sizeof(int32_t)));

	at.commanders = save.size();
	StaticCommanderData commanders{};
	commanders.numCommanders = 1;
	save.push_back(bytesOf(commanders));
	save.push_back(Bytes(sizeof(CommanderData)));

	at.logistics = save.size();
	save.push_back(textOf("the campaign"));
	save.push_back(bytesOf(int32_t{4}));
	save.push_back(textOf("END"));
	if (places)
		*places = at;
	return save;
}

struct Result
{
	std::string why;
	MissionSettings settings;
};

const Install kInstall{
	[](std::string_view mission) { return mission == "mc2_01"; },
	[](std::string_view script) { return script.starts_with("data/missions/"); },
	[](long type) { return type == 210; },
};

// Writes the packets as Mission::save does, slots to spare, and checks them.
Result check(const Packets& packets, const Install& install = kInstall, const std::function<void(Bytes&)>& damage = {}, size_t spare = 16)
{
	{
		PacketFile out;
		REQUIRE(out.create(kSave) == NO_ERR);
		out.reserve(static_cast<unsigned int>(packets.size() + spare));
		for (size_t i = 0; i < packets.size(); ++i)
			if (!packets[i].empty())
			{
				Bytes packet = packets[i];
				out.writePacket(static_cast<int>(i), packet.data(), static_cast<unsigned int>(packet.size()),
					packet.size() > 1000 ? STORAGE_TYPE_ZLIB : STORAGE_TYPE_RAW);
			}
		out.close();
	}
	if (damage)
	{
		std::ifstream in(kSave, std::ios::binary);
		Bytes file(std::istreambuf_iterator<char>(in), {});
		in.close();
		damage(file);
		std::ofstream out(kSave, std::ios::binary);
		out.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
	}
	Result result;
	{
		PacketFile in;
		REQUIRE(in.open(kSave) == NO_ERR);
		result.why = mc2::save::checkSave(in, install, result.settings);
	}
	std::remove(kSave);
	return result;
}

} // namespace

TEST_SUITE("SaveCheck") {

TEST_CASE("a whole save is accepted, and its settings read") {
	const Result r = check(validSave());
	CHECK(r.why == "");
	CHECK(r.settings.missionName == "mc2_01");
	CHECK(r.settings.scriptName == "mc2_01");
	CHECK(r.settings.timeLimit == -1.0f);
	CHECK(r.settings.resourcePoints == 7000);
	CHECK(r.settings.tuneNum == 3);
	CHECK(r.settings.music == 7);
	CHECK(r.settings.operationId == 1);
	CHECK(r.settings.missionId == 2);
	CHECK(r.settings.scriptHandle == 5);
	CHECK(r.settings.active);
	CHECK(r.settings.actualTime == 12.5f);
	CHECK(r.settings.runningTime == 11.5f);
	CHECK(r.settings.scenarioTime == 10.5f);
	CHECK(r.settings.heldTime == 4.0f);
	CHECK(r.settings.dropZone[2] == 3.0f);
}

TEST_CASE("a save without any one packet is refused") {
	// from the mission's settings on: the version is the caller's to check. An
	// empty object slot is told from the next one only by the count, too
	const Packets whole = validSave();
	for (size_t i = 2; i < whole.size(); ++i)
	{
		CAPTURE(i);
		Packets save = whole;
		save.erase(save.begin() + static_cast<long>(i));
		CHECK(check(save).why != "");
		if (whole[i].empty())
			continue;
		save = whole;
		save[i].clear();
		CHECK(check(save).why != "");
	}
}

TEST_CASE("a save that stops early is refused, at any length") {
	const Packets whole = validSave();
	for (size_t length = 0; length < whole.size(); ++length)
	{
		CAPTURE(length);
		const Packets save(whole.begin(), whole.begin() + static_cast<long>(length));
		CHECK(check(save).why != "");
		// with no slots to spare, a seek past the last one would end the game
		if (length > 0)
			CHECK(check(save, kInstall, {}, 0).why != "");
	}
}

TEST_CASE("a changed byte in a packed packet is refused") {
	Places at{};
	const Packets save = validSave(&at);
	REQUIRE(save[at.pilots + 1].size() > 1000);
	const Result r = check(save, kInstall, [&](Bytes& file) {
		// the end of the pilot's packet, zlib's check of the rest; its place is in the seek table
		auto entry = [&file](size_t slot) {
			uint32_t value = 0;
			std::memcpy(&value, file.data() + TABLE_ENTRY(slot), sizeof(value));
			return GetPacketOffset(value);
		};
		file[entry(at.pilots + 2) - 1] ^= 0xFF;
	});
	CHECK(r.why.find("damaged") != std::string::npos);
}

TEST_CASE("counts that do not fit are refused") {
	Places at{};
	const Packets whole = validSave(&at);
	auto withCount = [&whole](size_t packet, size_t offset, int32_t value) {
		Packets save = whole;
		REQUIRE(save[packet].size() >= offset + sizeof(value));
		std::memcpy(save[packet].data() + offset, &value, sizeof(value));
		return check(save).why;
	};
	for (int32_t bad : {-1, 0x7FFFFFFF})
	{
		CAPTURE(bad);
		CHECK(withCount(at.movement, 0, bad) != "");
		CHECK(withCount(at.movement + 4 + 6, 0, bad) != "");		// areas
		CHECK(withCount(at.movement + 4 + 7, 0, bad) != "");		// doors
		CHECK(withCount(at.scripts, 4, bad) != "");
		CHECK(withCount(at.scripts, whole[at.scripts].size() - 1 - sizeof(int32_t), bad) != "");	// the mark
		CHECK(withCount(at.pilots, offsetof(StaticMechWarriorData, numWarriors), bad) != "");
		CHECK(withCount(at.teams, offsetof(TeamStaticData, numTeams), bad) != "");
		CHECK(withCount(at.objects, offsetof(ObjectManagerData, numBuildings), bad) != "");
		CHECK(withCount(at.objects, offsetof(ObjectManagerData, numLights), bad) != "");
		CHECK(withCount(at.commanders, offsetof(StaticCommanderData, numCommanders), bad) != "");
	}
	CHECK(withCount(at.scripts, 8, 0) != "");		// fewer modules than libraries
	// a map number of 8 bytes, which its reader has no room for
	Packets save = whole;
	save[at.movement + 4 + 3] = bytesOf(int64_t{SECTOR_DIM});
	CHECK(check(save).why.find("8 bytes") != std::string::npos);
	// a building where the list says a turret
	save = whole;
	ObjectManagerData objects{};
	objects.numTurrets = 1;
	objects.numLights = 1;
	save[at.objects] = bytesOf(objects);
	CHECK(check(save).why.find("not as many") != std::string::npos);
	// an object of a size no object has
	save = whole;
	save[at.objects + 2].push_back(0);
	CHECK(check(save).why.find("unknown kind") != std::string::npos);
}

TEST_CASE("mission data: what must be there, and what an older save lacks") {
	Packets save = validSave();
	save[2] = missionFit("ScenarioTime");
	CHECK(check(save).why.find("ScenarioTime") != std::string::npos);
	save[2] = missionFit("MissionName");
	CHECK(check(save).why.find("MissionName") != std::string::npos);
	save[2] = textOf("not a FIT file");
	CHECK(check(save).why != "");
	// from before a cut could hold the battle
	save[2] = missionFit("HeldTime");
	const Result r = check(save);
	CHECK(r.why == "");
	CHECK(r.settings.heldTime == 0.0f);
	// from before the music was kept
	save[2] = missionFit("Music");
	const Result silent = check(save);
	CHECK(silent.why == "");
	CHECK(silent.settings.music == -1);
}

TEST_CASE("a save whose mission, scripts or objects are not installed is refused") {
	Install install = kInstall;
	install.hasMission = [](std::string_view) { return false; };
	CHECK(check(validSave(), install).why.find("mission mc2_01") != std::string::npos);
	install = kInstall;
	install.hasScript = [](std::string_view path) { return path.find("mc2_01") == std::string_view::npos; };
	CHECK(check(validSave(), install).why.find("mc2_01.abl") != std::string::npos);
	install = kInstall;
	install.hasObjectType = [](long) { return false; };
	CHECK(check(validSave(), install).why.find("object type 210") != std::string::npos);
}

} // TEST_SUITE
