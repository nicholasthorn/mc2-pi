#include "mclib.h"
#include "mercmode.h"

#include <utils/replace_open.h>

#include <cstdio>

namespace {

std::string readString(FitIniFile& file, const char* key)
{
	char buffer[1024];
	buffer[0] = 0;
	if (file.readIdString(key, buffer, sizeof(buffer) - 1) != NO_ERR)
		return "";
	return buffer;
}

// the value of "<name><i>", as lists are written: Start0, Start1, ...
std::string readNumbered(FitIniFile& file, const char* name, long i)
{
	char key[32];
	snprintf(key, sizeof(key), "%s%ld", name, i);
	return readString(file, key);
}

long readLong(FitIniFile& file, const char* key, long fallback)
{
	long value = fallback;
	return file.readIdLong(key, value) == NO_ERR ? value : fallback;
}

void clampWorld(MercState& state, long count)
{
	if (state.world >= count)
		state.world = count - 1;
	if (state.world < 0)
		state.world = 0;
}

std::string readWholeFile(const char* path)
{
	File file;
	if (file.open(path) != NO_ERR)
		return "";
	const unsigned long length = file.getLength();
	std::string text(length, '\0');
	if (length && static_cast<unsigned long>(file.read(reinterpret_cast<MemoryPtr>(&text[0]), length)) != length)
		text.clear();
	file.close();
	return text;
}

// The start pair this contract uses on its map, from the survey's file beside
// the campaign file. False when the file, the map or the pair is not there:
// the contract then starts where the stock mission did. spots: the map's
// quiet places for civilians and targets: its buildings worth a demolition
// job, both from the same file.
bool pickStart(const MercState& state, const MercContract& contract, long slot, MercStart& start,
	std::vector<MercSpot>& spots, std::vector<MercTarget>& targets)
{
	FullPathFileName path;
	path.init(campaignPath, "mercstarts", ".txt");
	FitIniFile file;
	if (file.open(path) != NO_ERR)
		return false;
	bool found = false;
	if (file.seekBlock(contract.map.c_str()) == NO_ERR) {
		const long pick = mercPickStart(state, slot, readLong(file, "NumStarts", 0));
		if (pick >= 0) {
			char key[32];
			sprintf(key, "Start%ld", pick);
			found = mercParseStart(readString(file, key), start);
			if (!found)
				PAUSE(("Mercenary: bad %s for %s in mercstarts.txt", key, contract.map.c_str()));
		}
		const long numSpots = readLong(file, "NumSpots", 0);
		for (long i = 0; i < numSpots; i++) {
			MercSpot spot;
			if (mercParseSpot(readNumbered(file, "Spot", i), spot))
				spots.push_back(spot);
		}
		// only a demolition names a building
		const long numTargets = contract.job == MERC_JOB_DEMOLITION ? readLong(file, "NumTargets", 0) : 0;
		for (long i = 0; i < numTargets; i++) {
			MercTarget target;
			if (mercParseTarget(readNumbered(file, "Target", i), target))
				targets.push_back(target);
		}
	}
	file.close();
	return found;
}

// false on a stock mission that gave no contract, so the board can skip it
bool writeContract(const MercState& state, const MercWorld& world, const MercContract& rolled, long slot)
{
	FullPathFileName source;
	source.init(missionPath, rolled.map.c_str(), ".fit");
	MercContract contract = rolled;
	MercStart start;
	std::vector<MercSpot> spots;
	std::vector<MercTarget> targets;
	const bool varied = pickStart(state, contract, slot, start, spots, targets);
	mercSettleJob(contract, state, world, slot, varied ? &start : nullptr, spots, targets);
	if (varied)
		contract.crowds = mercRollCrowds(state, world, contract, slot, start, spots);
	const std::string fit = mercBuildContractFit(readWholeFile(source), contract, varied ? &start : nullptr);
	if (fit.empty()) {
		PAUSE(("Mercenary: no contract can be made from mission %s", contract.map.c_str()));
		return false;
	}

	FullPathFileName path;
	path.init(savePath, contract.fileName.c_str(), ".fit", true);
	FILE* out = fopenReplacing(path, "wb");
	if (!out) {
		PAUSE(("Mercenary: cannot write %s", (const char*)path));
		return false;
	}
	for (const char c : fit) {
		if (c == '\n')
			fputc('\r', out);
		fputc(c, out);
	}
	fclose(out);
	// what a playtest log cannot tell from the objectives alone
	printf("[MERC] contract %s: %s%s, %s start, %zu garrison, %zu civilians, %zu crowds\n",
		contract.fileName.c_str(),
		contract.champion ? "licence fight" : contract.rival ? "rival" : mercJobName(contract.job),
		contract.rain ? ", rain" : "", varied ? "surveyed" : "stock",
		contract.garrison.size(), contract.civilians.size(), contract.crowds.size());
	return true;
}

} // namespace

bool MercMode::init(FitIniFile& campaign)
{
	if (campaign.seekBlock("Merc") != NO_ERR)
		return false;

	const long count = readLong(campaign, "NumWorlds", 0);
	state = MercState();
	state.world = readLong(campaign, "StartWorld", 0);
	state.seed = static_cast<uint32_t>(readLong(campaign, "Seed", 1));
	rival.name = readString(campaign, "RivalName");
	rival.unit = readString(campaign, "RivalUnit");
	rival.mechs = mercParseUnits(readString(campaign, "RivalMechs"));

	worlds.clear();
	for (long i = 0; i < count; i++) {
		char blockName[32];
		sprintf(blockName, "MercWorld%ld", i);
		if (campaign.seekBlock(blockName) != NO_ERR) {
			PAUSE(("Mercenary: no block %s in the campaign file", blockName));
			continue;
		}
		MercWorld w;
		w.name = readString(campaign, "Name");
		w.faction = readString(campaign, "Faction");
		w.description = readString(campaign, "Description");
		w.championName = readString(campaign, "ChampionName");
		w.shopFile = readString(campaign, "Shop");
		w.operationFile = readString(campaign, "OperationFile");
		w.maps = mercParseList(readString(campaign, "Maps"));
		w.nightMaps = mercParseList(readString(campaign, "NightMaps"));
		w.enemies = mercParseUnits(readString(campaign, "Enemies"));
		w.champions = mercParseUnits(readString(campaign, "Champions"));
		w.garrison = mercParseUnits(readString(campaign, "Garrison"));
		w.civilians = mercParseUnits(readString(campaign, "Civilians"));
		w.garrisonCommander = readString(campaign, "GarrisonCommander");
		w.civilianLeader = readString(campaign, "CivilianLeader");
		const long numLocals = readLong(campaign, "NumLocals", 0);
		for (long k = 0; k < numLocals; k++) {
			MercVoice voice;
			if (mercParseVoice(readNumbered(campaign, "Local", k), voice))
				w.locals.push_back(voice);
		}
		w.requiredLicences = readLong(campaign, "RequiredLicences", 0);
		w.jumpCost = readLong(campaign, "JumpCost", 0);
		w.tier = readLong(campaign, "Tier", 1);
		worlds.push_back(w);
	}
	if (worlds.empty()) {
		PAUSE(("Mercenary: the campaign file has no worlds"));
		return false;
	}
	if (worldCount() > MERC_MAX_WORLDS) {
		PAUSE(("Mercenary: the star map holds %ld worlds, the campaign file has %ld", MERC_MAX_WORLDS, worldCount()));
		worlds.resize(static_cast<size_t>(MERC_MAX_WORLDS));
	}
	clampWorld(state, worldCount());
	return true;
}

const std::vector<MercMode::Entry>& MercMode::rebuild(long cBills)
{
	board.clear();

	// a save from a changed campaign file must not index past the list
	clampWorld(state, worldCount());

	// three contracts then the worlds: the star map's buttons are in this order
	for (long slot = 0; slot < 3; slot++) {
		// the rival takes the middle slot: the champion's stays open
		const MercContract contract = slot == 1 && mercRivalDue(state, rival)
			? mercRollRivalContract(state, worlds, rival, slot)
			: mercRollContract(state, world(), slot);
		Entry e;
		if (writeContract(state, world(), contract, slot)) {
			e.fileName = contract.fileName;
			e.champion = contract.champion;
			e.rival = contract.rival;
		} else {
			// kept, so the worlds stay on their own buttons
			e.fileName = "merc_none" + std::to_string(slot);
			e.title = "No work";
			e.description = "Nothing on this board today.";
			e.unavailable = true;
		}
		board.push_back(e);
	}

	for (long i = 0; i < worldCount(); i++)
		board.push_back(jumpEntry(i, cBills));
	return board;
}

MercMode::Entry MercMode::jumpEntry(long i, long cBills) const
{
	const MercWorld& w = worldAt(i);
	Entry e;
	char text[1024];
	sprintf(text, "merc_jump%ld", i);
	e.fileName = text;
	e.jumpWorld = i;
	e.title = "Jump to " + w.name;
	e.jumpOpen = mercCanJump(state, worlds, i) && cBills >= w.jumpCost;
	if (i == state.world)
		e.description = "You are here.";
	else if (state.licences < w.requiredLicences)
		e.description = "The guild will not clear this jump until you hold more licences.";
	else if (cBills < w.jumpCost)
		e.description = "You cannot afford this jump.";
	else {
		S_snprintf(text, sizeof(text), "%s, held by %s. %s Jump cost: %ld C-Bills. Press Next to jump.",
			w.name.c_str(), w.faction.c_str(), w.description.c_str(), w.jumpCost);
		e.description = text;
	}
	return e;
}

void MercMode::refreshJumps(long cBills)
{
	for (Entry& e : board)
		if (e.jumpWorld >= 0)
			e = jumpEntry(e.jumpWorld, cBills);
}

const MercMode::Entry* MercMode::entry(const char* fileName) const
{
	for (const Entry& e : board)
		if (S_stricmp(e.fileName.c_str(), fileName) == 0)
			return &e;
	return nullptr;
}

const char* mercMissionTerrain(const char* missionName)
{
	static std::string terrain;
	terrain = mercContractMap(missionName);
	return terrain.empty() ? missionName : terrain.c_str();
}

void mercMissionFitPath(FullPathFileName& path, const char* missionName)
{
	if (mercIsContractName(missionName))
		path.init(savePath, missionName, ".fit", true);
	else
		path.init(missionPath, missionName, ".fit");
}

long mercOpenMissionFit(FitIniFile& file, const char* missionName)
{
	FullPathFileName path;
	mercMissionFitPath(path, missionName);
	// the save directory can have capitals: File::open lowers names unless told not to
	return file.open(path, READ, 50, mercIsContractName(missionName));
}
