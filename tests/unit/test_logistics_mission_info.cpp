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

TEST_CASE("campaign results use the completed mission's salvage and pilot review settings")
{
	// Ported from the remaster (af81230e8). The player picks the second of
	// three missions; completing it moves currentMission back to the first
	// one still open, so the slot before the current one is not the mission
	// just played. The screens used to follow the last mission's flags.
	const char* names[3] = {"lmi_first", "lmi_chosen", "lmi_last"};
	std::string files[3];
	for (int i = 0; i < 3; i++)
		files[i] = writeFit(names[i],
			"[MissionSettings]\r\nst MissionName = \"m\"\r\nst Blurb2 = \"b\"\r\n"
			"f DropWeightLimit = 200\r\n");
	const MissionPathHere here;

	LogisticsMissionInfo info;
	CHECK(initFrom(info, "lmi_results",
		"[Campaign]\r\nst CampaignName = \"x\"\r\nl GroupCount = 1\r\n"
		"[Group0]\r\nl NumberToComplete = 3\r\nst Video = \"v\"\r\nl MissionCount = 3\r\n"
		"[Group0Mission0]\r\nst FileName = \"lmi_first\"\r\nb Mandatory = true\r\n"
		"b Hidden = false\r\nb CompletePrevious = false\r\n"
		"[Group0Mission1]\r\nst FileName = \"lmi_chosen\"\r\nb Mandatory = true\r\n"
		"b Hidden = false\r\nb CompletePrevious = false\r\n"
		"b PlaySalvage = true\r\nb PlayPilotPromotion = true\r\n"
		"[Group0Mission2]\r\nst FileName = \"lmi_last\"\r\nb Mandatory = true\r\n"
		"b Hidden = false\r\nb CompletePrevious = false\r\n"
		"b PlaySalvage = false\r\nb PlayPilotPromotion = false\r\n"));
	REQUIRE(info.setNextMission("lmi_chosen") == 0);
	info.setMissionComplete();
	CHECK(info.getLastMission() == "lmi_chosen");
	CHECK_FALSE(info.skipSalvageScreen());
	CHECK_FALSE(info.skipPilotReview());

	// and the other way round: the chosen mission's "no screens" is kept
	LogisticsMissionInfo first;
	CHECK(initFrom(first, "lmi_results",
		"[Campaign]\r\nst CampaignName = \"x\"\r\nl GroupCount = 1\r\n"
		"[Group0]\r\nl NumberToComplete = 2\r\nst Video = \"v\"\r\nl MissionCount = 2\r\n"
		"[Group0Mission0]\r\nst FileName = \"lmi_first\"\r\nb Mandatory = true\r\n"
		"b Hidden = false\r\nb CompletePrevious = false\r\n"
		"b PlaySalvage = false\r\nb PlayPilotPromotion = false\r\n"
		"[Group0Mission1]\r\nst FileName = \"lmi_last\"\r\nb Mandatory = true\r\n"
		"b Hidden = false\r\nb CompletePrevious = false\r\n"));
	REQUIRE(first.setNextMission("lmi_first") == 0);
	first.setMissionComplete();
	CHECK(first.skipSalvageScreen());
	CHECK(first.skipPilotReview());

	for (const std::string& file : files)
		std::remove(file.c_str());
}

TEST_CASE("campaign results before any mission is complete skip nothing")
{
	LogisticsMissionInfo info;
	CHECK_FALSE(info.skipSalvageScreen());
	CHECK_FALSE(info.skipPilotReview());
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

namespace
{

// A campaign of one operation, three missions that each pay another sum, in the
// working directory for as long as a test case runs.
struct PayingCampaign
{
	const MissionPathHere here;
	std::string files[4];

	PayingCampaign()
	{
		const char* names[3] = {"lmi_pay0", "lmi_pay1", "lmi_pay2"};
		const long pay[3] = {1000, 2000, 4000};
		std::string campaign = "[Campaign]\r\nst CampaignName = \"x\"\r\nl GroupCount = 1\r\nl CBills = 50000\r\n"
			"[Group0]\r\nl NumberToComplete = 3\r\nst Video = \"v\"\r\nl MissionCount = 3\r\n";
		for (int i = 0; i < 3; i++)
		{
			files[i] = writeFit(names[i], ("[MissionSettings]\r\nst MissionName = \"m\"\r\nst Blurb2 = \"b\"\r\n"
				"l AdditionalCBills = " + std::to_string(pay[i]) + "\r\nf DropWeightLimit = 200\r\n").c_str());
			campaign += "[Group0Mission" + std::to_string(i) + "]\r\nst FileName = \"" + names[i] + "\"\r\n"
				"b Mandatory = true\r\nb Hidden = false\r\nb CompletePrevious = false\r\n";
		}
		files[3] = writeFit("lmi_paying", campaign.c_str());
	}
	~PayingCampaign()
	{
		for (const std::string& file : files)
			std::remove(file.c_str());
	}

	void start(LogisticsMissionInfo& info) const
	{
		FitIniFile file;
		REQUIRE(file.open(files[3].c_str()) == NO_ERR);
		REQUIRE(info.init(file) == 0);
		REQUIRE(info.setNextMission("lmi_pay0") == 0);
	}
};

void saveTo(const char* path, LogisticsMissionInfo& info)
{
	FitIniFile file;
	REQUIRE(file.create(path) == NO_ERR);
	file.writeBlock("General");
	info.save(file);
	file.close();
}

void loadFrom(const char* path, LogisticsMissionInfo& info)
{
	FitIniFile file;
	REQUIRE(file.open(path) == NO_ERR);
	REQUIRE(info.load(file) == 0);
	file.close();
	std::remove(path);
}

void reload(LogisticsMissionInfo& from, LogisticsMissionInfo& to)
{
	saveTo("lmi_save.fit", from);
	loadFrom("lmi_save.fit", to);
}

} // namespace

// A loaded campaign must play on as the saved one would have: a load used to
// pick the mission at the completed count and pay its AdditionalCBills again
// (remaster c73db5d08).
TEST_CASE("campaign load: a reload part way through an operation pays nothing")
{
	const PayingCampaign campaign;
	LogisticsMissionInfo played;
	campaign.start(played);
	played.setMissionComplete();
	const int balance = played.getCBills();

	LogisticsMissionInfo once, twice;
	reload(played, once);
	CHECK(once.getCBills() == balance);
	reload(once, twice);
	CHECK(twice.getCBills() == balance);

	REQUIRE(played.setNextMission("lmi_pay2") == 0);
	REQUIRE(twice.setNextMission("lmi_pay2") == 0);
	CHECK(twice.getCBills() == played.getCBills());
}

TEST_CASE("campaign load: the mission the player had picked is still picked")
{
	const PayingCampaign campaign;
	LogisticsMissionInfo played;
	campaign.start(played);
	played.setMissionComplete();
	REQUIRE(played.setNextMission("lmi_pay2") == 0);

	LogisticsMissionInfo loaded;
	reload(played, loaded);
	CHECK(loaded.getCBills() == played.getCBills());
	CHECK(loaded.getCurrentMission() == "lmi_pay2");

	played.setMissionComplete();
	loaded.setMissionComplete();
	CHECK(loaded.getLastMission() == "lmi_pay2");
	CHECK(loaded.getCBills() == played.getCBills());
}

TEST_CASE("campaign load: missions done out of order do not change the balance")
{
	// one mission done, but not the first: the mission at the completed
	// count is the one already done
	const PayingCampaign campaign;
	LogisticsMissionInfo played;
	campaign.start(played);
	REQUIRE(played.setNextMission("lmi_pay1") == 0);
	played.setMissionComplete();

	LogisticsMissionInfo loaded;
	reload(played, loaded);
	CHECK(loaded.getCBills() == played.getCBills());
	REQUIRE(played.setNextMission("lmi_pay2") == 0);
	REQUIRE(loaded.setNextMission("lmi_pay2") == 0);
	CHECK(loaded.getCBills() == played.getCBills());
}

TEST_CASE("campaign load: a save naming no mission of the operation picks an open one, unpaid")
{
	const PayingCampaign campaign;
	const char* names[2] = {"", "st MissionFileName = \"lmi_gone\"\r\n"};
	for (const char* name : names)
	{
		// the first and second missions are done
		const std::string save = writeFit("lmi_save", (std::string("[General]\r\nst CampaignFile = \"lmi_paying.fit\"\r\n"
			"st PlayerName = \"\"\r\nl CBills = 7000\r\nl Group = 0\r\nb BigMoviePlayed = false\r\n") + name +
			"l Mission0 = 0\r\nl Mission1 = 1\r\nl CompletedMissions = 2\r\n").c_str());
		LogisticsMissionInfo loaded;
		loadFrom(save.c_str(), loaded);
		CHECK(loaded.getCBills() == 7000);
		CHECK(loaded.getCurrentMission() == "lmi_pay2");
	}
}
