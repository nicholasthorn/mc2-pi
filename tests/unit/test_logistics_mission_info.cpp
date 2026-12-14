// tests/unit/test_logistics_mission_info.cpp
//
// Ported from the Vulkan remaster (tests/unit/test_logistics_mission_info_guards.cpp,
// fix d364cceb0). A campaign file with no usable group is refused by
// LogisticsMissionInfo::init, and the accessors answer empty when there is no
// current group (no campaign loaded, a refused file, or a finished campaign,
// whose stage has moved past the last group) instead of indexing past `groups`.
// init's Assert STOPs the game on such a file (it carries on, and init returns
// -1, under MC2_STOP_EXITS=0); here fuzzGuarded catches the STOP as a refusal.

#include "doctest.h"

#include "fuzz/fuzz_support.h"
#include "logisticsmissioninfo.h"
#include "inifile.h"
#include "paths.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{

// Points missionPath at the working directory, where the tests write their
// mission files, and puts it back however the test case ends.
struct MissionPathHere
{
	std::string saved = missionPath;
	MissionPathHere() { missionPath[0] = '\0'; }
	~MissionPathHere() { strcpy(missionPath, saved.c_str()); }
};

std::string writeFit(const char* name, const char* body)
{
	const std::string path = std::string(name) + ".fit";
	FILE* fp = fopen(path.c_str(), "wb");
	REQUIRE(fp != nullptr);
	fputs("FITini\r\n", fp);
	fputs(body, fp);
	fclose(fp);
	return path;
}

bool initFrom(LogisticsMissionInfo& info, const char* name, const char* body)
{
	const std::string path = writeFit(name, body);
	FitIniFile file;
	REQUIRE(file.open(path.c_str()) == NO_ERR);
	bool ok = false;
	const bool accepted = fuzzGuarded([&] { ok = info.init(file) == 0; });
	file.close();
	std::remove(path.c_str());
	return accepted && ok;
}

void checkNoGroup(LogisticsMissionInfo& info)
{
	const char* names[4];
	int count = 4;
	CHECK(info.getAvailableMissions(names, count) == 0);
	CHECK(count == 0);
	count = 4;
	CHECK(info.getCurrentMissions(names, count) == 0);
	CHECK(count == 0);
	CHECK(info.getCurrentPurchaseFile().Length() == 0);
	CHECK_FALSE(info.getMissionAvailable("m0101"));
	CHECK(info.setNextMission("m0101") != 0);
}

} // namespace

TEST_CASE("campaign init: GroupCount 0 and a missing CampaignName are refused")
{
	LogisticsMissionInfo zero;
	CHECK_FALSE(initFrom(zero, "lmi_guard_zero",
		"[Campaign]\r\nst CampaignName = \"x\"\r\nl GroupCount = 0\r\n"));
	checkNoGroup(zero);

	LogisticsMissionInfo unnamed;
	CHECK_FALSE(initFrom(unnamed, "lmi_guard_unnamed", "[Campaign]\r\nl GroupCount = 1\r\n"));
}

TEST_CASE("campaign accessors answer empty once the campaign is finished")
{
	// winning the last group's last mission moves currentStage to groupCount
	const std::string mission = writeFit("lmi_last_mission",
		"[MissionSettings]\r\nst MissionName = \"Last\"\r\nst Blurb2 = \"b\"\r\n"
		"f DropWeightLimit = 200\r\n");
	const MissionPathHere here;

	LogisticsMissionInfo info;
	CHECK(initFrom(info, "lmi_finished",
		"[Campaign]\r\nst CampaignName = \"x\"\r\nl GroupCount = 1\r\n"
		"[Group0]\r\nl NumberToComplete = 1\r\nst Video = \"v\"\r\nl MissionCount = 1\r\n"
		"[Group0Mission0]\r\nst FileName = \"lmi_last_mission\"\r\nb Mandatory = true\r\n"
		"b Hidden = false\r\nb CompletePrevious = false\r\n"));
	CHECK(info.setNextMission("lmi_last_mission") == 0);
	info.setMissionComplete();
	CHECK(info.campaignOver());
	checkNoGroup(info);

	std::remove(mission.c_str());
}

TEST_CASE("solo mission plays logistics, not the quickstart lance")
{
	// beginMission takes MISSION_LOAD_SP_QUICKSTART (the mission's authored
	// lance) when skipLogistics() is true, ignoring the player's mech bay.
	const std::string path = writeFit("lmi_solo_mission",
		"[MissionSettings]\r\nst MissionName = \"Honor Guard\"\r\nst Blurb2 = \"b\"\r\n"
		"f DropWeightLimit = 200\r\n");
	const MissionPathHere here;

	LogisticsMissionInfo info;
	info.setSingleMission("lmi_solo_mission");
	CHECK(info.isSingleMission());
	CHECK_FALSE(info.skipLogistics());

	std::remove(path.c_str());
}
