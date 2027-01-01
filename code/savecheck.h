// code/savecheck.h -- an in-mission save, checked whole before anything of the
// running mission is touched.
//
// Mission::load takes the running mission down before it rebuilds the saved
// one, and the readers it then calls trust the packets they are given: a
// missing one ends the game. checkSave walks the save as those readers will,
// from the mission's settings to the closing "END", and says what is wrong.
// What it cannot see is a changed byte in a packet stored raw: those have no
// checksum (the zlib ones do).
#pragma once

#include "scriptstate.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

class PacketFile;

namespace mc2::save {

// The [MissionSettings], [Script] and [ScriptState] blocks.
struct MissionSettings
{
	std::string missionName;
	std::string scriptName;		// empty when the save names none
	float timeLimit = 0.0f;
	long resourcePoints = 0;
	unsigned char tuneNum = 0;
	long music = -1;			// what was playing: -1 for nothing, and in saves from before it was kept
	long operationId = 0;
	long missionId = 0;
	long scriptHandle = 0;
	bool active = false;
	float actualTime = 0.0f;
	float runningTime = 0.0f;
	float scenarioTime = 0.0f;
	float heldTime = 0.0f;		// 0 in saves from before a cut could hold the battle
	float dropZone[3] = {0.0f, 0.0f, 0.0f};
	std::optional<ScriptState> scripts;	// none in saves from before the block
	long campaignPacket = 0;	// where the check found the campaign data: the load must get there too
};

// What the save needs that is outside it. Each returns whether it is there.
struct Install
{
	std::function<bool(std::string_view missionName)> hasMission;
	std::function<bool(std::string_view path)> hasScript;
	std::function<bool(long objectTypeNum)> hasObjectType;
};

// Reads the settings and checks every packet from them on. Returns why the
// save cannot be loaded, empty when it can. The version packet and the
// logistics data's own content are the caller's (openSave in saveload.cpp).
std::string checkSave(PacketFile& save, const Install& install, MissionSettings& settings);

} // namespace mc2::save
