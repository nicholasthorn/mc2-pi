// code/savecheck.cpp: see savecheck.h

#include "savecheck.h"

#include "savewalk.h"

#include <gameobj.h>
#include <terrobj.h>
#include <bldng.h>
#include <turret.h>
#include <gate.h>
#include <artlry.h>
#include <carnage.h>
#include <mech.h>
#include <gvehicl.h>
#include <weaponbolt.h>
#include <objmgr.h>
#include <team.h>
#include <comndr.h>
#include <warrior.h>
#include <move.h>
#include <abl.h>
#include <globalmapio.h>
#include <globalmap_limits.h>
#include <inifile.h>

#include <array>
#include <climits>
#include <cstddef>
#include <cstring>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace mc2::save {

namespace {

std::optional<MissionSettings> readSettings(SaveWalk& walk)
{
	if (!walk.any("mission data"))
		return std::nullopt;
	std::vector<unsigned char> text = walk.data();
	File memory;
	FitIniFile fit;
	if (!walk.require("mission data", memory.open(reinterpret_cast<const char*>(text.data()), static_cast<int>(text.size())) == NO_ERR
			&& fit.open(&memory, static_cast<unsigned long>(text.size())) == NO_ERR, "is not a FIT file"))
		return std::nullopt;

	if (!walk.require("mission data", fit.seekBlock("MissionSettings") == NO_ERR, "has no MissionSettings"))
		return std::nullopt;
	auto need = [&walk](std::string_view key, long result) {
		return walk.require(key, result == NO_ERR, "is missing from the mission data");
	};
	MissionSettings s;
	char name[80] = {};
	if (!need("MissionName", fit.readIdString("MissionName", name, sizeof(name) - 1)) ||
		!walk.require("MissionName", name[0] != 0, "is empty") ||
		!need("TimeLimit", fit.readIdFloat("TimeLimit", s.timeLimit)) ||
		!need("ResourcePoints", fit.readIdLong("ResourcePoints", s.resourcePoints)) ||
		!need("scenarioTuneNum", fit.readIdUChar("scenarioTuneNum", s.tuneNum)) ||
		!need("OperationId", fit.readIdLong("OperationId", s.operationId)) ||
		!need("MissionId", fit.readIdLong("MissionId", s.missionId)) ||
		!need("ABLScriptHandle", fit.readIdLong("ABLScriptHandle", s.scriptHandle)) ||
		!need("Active", fit.readIdBoolean("Active", s.active)) ||
		!need("ActualTime", fit.readIdFloat("ActualTime", s.actualTime)) ||
		!need("RunningTime", fit.readIdFloat("RunningTime", s.runningTime)) ||
		!need("ScenarioTime", fit.readIdFloat("ScenarioTime", s.scenarioTime)) ||
		!need("DropZoneX", fit.readIdFloat("DropZoneX", s.dropZone[0])) ||
		!need("DropZoneY", fit.readIdFloat("DropZoneY", s.dropZone[1])) ||
		!need("DropZoneZ", fit.readIdFloat("DropZoneZ", s.dropZone[2])))
		return std::nullopt;
	s.missionName = name;
	if (fit.readIdFloat("HeldTime", s.heldTime) != NO_ERR)
		s.heldTime = 0.0f;

	if (!walk.require("mission data", fit.seekBlock("Script") == NO_ERR, "has no Script"))
		return std::nullopt;
	char script[80] = {};
	if (fit.readIdString("ScenarioScript", script, sizeof(script) - 1) == NO_ERR)
		s.scriptName = script;
	s.scripts = readScriptState(fit);
	if (!walk.require("mission data", fit.seekBlock("Parts") == NO_ERR, "has no Parts") ||
		!walk.require("mission data", fit.seekBlock("Objectives Version") == NO_ERR, "has no objectives"))
		return std::nullopt;
	return s;
}

// A table of the movement data, by the reader the load uses.
template <class Stock, class Wide>
std::optional<std::vector<Stock>> readRecords(SaveWalk& walk, std::string_view what, long count,
	bool (*narrow)(Stock&, const Wide&), long scratchFrom = LONG_MAX)
{
	std::vector<Stock> records(static_cast<size_t>(count));
	if (!walk.step(what, [&](PacketFile& save, long packet) {
			return readPathRecords(&save, packet, records.data(), count, narrow, scratchFrom);
		}))
		return std::nullopt;
	return records;
}

// As GlobalMap::init reads one: ten numbers, then tables whose packets the
// counts give, one for each area with doors and two for each door.
bool walkGlobalMap(SaveWalk& walk)
{
	std::array<int32_t, 10> numbers{};
	for (int32_t& value : numbers)
	{
		const std::optional<int32_t> read = walk.record<int32_t>("movement data");
		if (!read)
			return false;
		value = *read;
	}
	const auto [version, height, width, sectorDim, sectorHeight, sectorWidth, numAreas, numDoors, numDoorInfos, numDoorLinks] = numbers;
	static_cast<void>(sectorDim);
	const globalmap::HeaderCounts counts{height, width, sectorHeight, sectorWidth, numAreas, numDoors, numDoorInfos, numDoorLinks};
	if (!walk.require("movement data", version == GLOBALMAP_VERSION_NUMBER, "is of an old version") ||
		!walk.require("movement data", !globalmap::rejectHeaderCounts(counts), "has a count out of range"))
		return false;

	if (!readRecords(walk, "area map", static_cast<long>(height) * width, narrowAreaMapCell))
		return false;
	const auto areas = readRecords(walk, "map areas", numAreas, narrowGlobalMapArea<GlobalMapArea>);
	if (!areas)
		return false;
	long infos = 0;
	for (const GlobalMapArea& area : *areas)
	{
		const long doorCount = area.numDoors;
		if (doorCount == 0)
			continue;
		infos += doorCount;
		if (!walk.require("map areas", doorCount > 0 && infos <= numDoorInfos, "have the wrong number of doors"))
			return false;
		if (!readRecords(walk, "area doors", doorCount, narrowDoorInfo<DoorInfo>))
			return false;
	}
	if (!walk.require("map areas", infos == numDoorInfos, "have the wrong number of doors"))
		return false;

	const auto doors = readRecords(walk, "map doors", static_cast<long>(numDoors) + NUM_DOOR_OFFSETS, narrowGlobalMapDoor<GlobalMapDoor>);
	if (!doors)
		return false;
	long links = 0;
	for (const GlobalMapDoor& door : *doors)
		for (int side = 0; side < 2; ++side)
		{
			const long count = door.numLinks[side] + NUM_EXTRA_DOOR_LINKS;
			links += count;
			if (!walk.require("map doors", count >= NUM_EXTRA_DOOR_LINKS && links <= numDoorLinks, "have the wrong number of links"))
				return false;
			// (what the links hold is the reader's to check: scratch ones are junk)
			if (!readRecords(walk, "door links", count, narrowDoorLink<DoorLink>, 0))
				return false;
		}
	return walk.require("map doors", links == numDoorLinks, "have the wrong number of links");
}

// As MOVE_readData.
bool walkMovement(SaveWalk& walk)
{
	const int32_t height = walk.record<int32_t>("map height").value_or(0);
	const int32_t width = walk.record<int32_t>("map width").value_or(0);
	if (!walk.record<int32_t>("map planet") ||
		!walk.require("map size", height > 0 && height <= globalmap::kMaxCellsPerSide &&
			width > 0 && width <= globalmap::kMaxCellsPerSide, "is out of range") ||
		!walk.sized("map cells", sizeof(MapCell) * static_cast<size_t>(height) * static_cast<size_t>(width)))
		return false;
	// on foot, hover, helicopter
	for (int map = 0; map < 3; ++map)
		if (!walkGlobalMap(walk))
			return false;

	const int32_t count = walk.number("special area count").value_or(0);
	if (!walk.require("special area count", count >= 0 && count <= MAX_SPECIAL_AREAS, "is out of range"))
		return false;
	if (count == 0)
		return walk.any("special areas");		// a filler
	std::vector<GameObjectFootPrint> prints(static_cast<size_t>(count));
	return walk.step("special areas", [&](PacketFile& save, long packet) { return readFootPrints(&save, packet, prints.data(), count); });
}

// The scripts' state (ABLi_saveEnvironment): three counts, then the name of
// each script file, which the load compiles again, then a mark.
bool walkScripts(SaveWalk& walk, const Install& install)
{
	if (!walk.any("script state"))
		return false;
	const std::vector<unsigned char>& data = walk.data();
	int32_t counts[3] = {};		// libraries, files, modules
	if (!walk.require("script state", data.size() > sizeof(counts), "is cut short"))
		return false;
	std::memcpy(counts, data.data(), sizeof(counts));
	if (!walk.require("script state", counts[0] >= 0 && counts[1] >= counts[0] && counts[2] >= counts[0], "has a count out of range"))
		return false;
	size_t at = sizeof(counts);
	for (int32_t i = 0; i < counts[1]; ++i)
	{
		const void* end = std::memchr(data.data() + at, 0, data.size() - at);
		if (!walk.require("script state", end != nullptr, "is cut short"))
			return false;
		const std::string name(reinterpret_cast<const char*>(data.data() + at));
		if (!walk.require("script " + name, install.hasScript(name), "is not in this install"))
			return false;
		at += name.size() + 1;
	}
	int32_t mark = 0;
	if (!walk.require("script state", data.size() - at >= sizeof(mark), "is cut short"))
		return false;
	std::memcpy(&mark, data.data() + at, sizeof(mark));
	return walk.require("script state", mark == ABL_ENV_MARK, "does not have its mark after the script names");
}

// A header with a count, then that many records of one size.
template <class Header, class Record>
bool walkList(SaveWalk& walk, std::string_view what, auto Header::* count, long least, long most)
{
	const std::optional<Header> header = walk.record<Header>(what);
	if (!header || !walk.require(what, (*header).*count >= least && (*header).*count <= most, "have a count out of range"))
		return false;
	for (long i = 0; i < (*header).*count; ++i)
		if (!walk.sized(what, sizeof(Record)))
			return false;
	return true;
}

// As GameObjectManager::Load: a slot for every object, its type told by its
// size, and as many of each as the header says.
bool walkObjects(SaveWalk& walk, const Install& install)
{
	const std::optional<ObjectManagerData> read = walk.record<ObjectManagerData>("object list");
	if (!read)
		return false;
	const ObjectManagerData& header = *read;
	struct Kind { size_t size; long want; };
	std::array<Kind, 9> kinds{{
		{sizeof(TerrainObjectData), header.numTerrainObjects},
		{sizeof(BuildingData), header.numBuildings},
		{sizeof(TurretData), header.numTurrets},
		{sizeof(GateData), header.numGates},
		{sizeof(ArtilleryData), header.numArtillery},
		{sizeof(CarnageData), header.numCarnage},
		{sizeof(MechData), header.maxMechs},
		{sizeof(GroundVehicleData), header.maxVehicles},
		{sizeof(WeaponBoltData), header.numWeapons},
	}};
	// slots the save leaves empty (getMaxObjects counts them)
	long slots = static_cast<long>(header.numElementals) + header.numLights;
	bool inRange = header.numElementals >= 0 && header.numLights >= 0;
	for (const Kind& kind : kinds)
	{
		inRange = inRange && kind.want >= 0;
		slots += kind.want;
	}
	if (!walk.require("object list", inRange && slots < walk.capacity(), "has a count out of range"))
		return false;

	std::set<int32_t> types;
	for (long i = 0; i <= slots; ++i)
	{
		if (!walk.slot("objects"))
			return false;
		const std::vector<unsigned char>& data = walk.data();
		if (data.empty())
			continue;
		bool known = false;
		for (Kind& kind : kinds)
			if (data.size() == kind.size)
			{
				known = true;
				--kind.want;
			}
		if (!walk.require("objects", known, "include one of an unknown kind"))
			return false;
		int32_t type = 0;			// GameObjectData's first field
		static_assert(offsetof(GameObjectData, objectTypeNum) == 0);
		std::memcpy(&type, data.data(), sizeof(type));
		const auto [at, isNew] = types.insert(type);
		if (type > 0 && isNew &&
			!walk.require("object type " + std::to_string(*at), install.hasObjectType(type), "is not in this install"))
			return false;
	}
	for (const Kind& kind : kinds)
		if (!walk.require("objects", kind.want == 0, "are not as many as its object list says"))
			return false;
	return walk.sized("watch list", sizeof(int32_t) * static_cast<size_t>(slots + 1));
}

} // namespace

std::string checkSave(PacketFile& save, const Install& install, MissionSettings& settings)
{
	SaveWalk walk(save, 2);		// after the version and the campaign's name
	const std::optional<MissionSettings> read = readSettings(walk);
	if (!read)
		return walk.why();
	settings = *read;
	if (walk.require("mission " + settings.missionName, install.hasMission(settings.missionName), "is not in this install") &&
		walkMovement(walk) &&
		walkScripts(walk, install) &&
		walkList<StaticMechWarriorData, MechWarriorData>(walk, "pilots", &StaticMechWarriorData::numWarriors, 0, MAX_WARRIORS) &&
		walkList<TeamStaticData, TeamData>(walk, "teams", &TeamStaticData::numTeams, 1, MAX_TEAMS) &&
		walkObjects(walk, install) &&
		walkList<StaticCommanderData, CommanderData>(walk, "commanders", &StaticCommanderData::numCommanders, 1, MAX_COMMANDERS))
		settings.campaignPacket = walk.at();
	if (walk.any("campaign data") &&
		walk.number("mission number") &&
		walk.sized("end marker", sizeof("END")))
		walk.require("end marker", std::memcmp(walk.data().data(), "END", sizeof("END")) == 0, "is not one");
	return walk.why();
}

} // namespace mc2::save
