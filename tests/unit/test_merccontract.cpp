#include "doctest.h"

#include "merccontract.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

MercWorld testWorld()
{
	MercWorld w;
	w.name = "Tarsus";
	w.faction = "Steiner";
	w.championName = "Iron Duke";
	w.shopFile = "purchase02";
	w.maps = {"mc2_02", "mc2_05", "mc2_07"};
	w.enemies = mercParseUnits("48:Raven,46:Wolfhound,16:Hunchback");
	w.champions = mercParseUnits("51:Atlas,58:Zeus");
	w.tier = 2;
	w.jumpCost = 15000;
	return w;
}

MercRival testRival()
{
	MercRival r;
	r.name = "Tessa Vane";
	r.unit = "the Black Lanterns";
	r.mechs = mercParseUnits("46:Wolfhound,16:Hunchback,58:Zeus,52:Madcat");
	return r;
}

const char* const kSource =
	"FITini \n\n"
	"[Water]\nf Elevation = -100.000000\n\n"
	"[Warriors]\nul NumWarriors = 3\n\n"
	"[Parts]\nul NumParts = 3\n\n"
	"[Warrior1]\nst Profile = \"pmp_bubba\"\nst Brain = \"PBrain\"\nl NumCells = 0\nl NumStaticVars = 0\n\n"
	"[Part1]\nul ObjectNumber = 45\nb PlayerPart = TRUE\nc TeamID = 0\nc CommanderID = 0\nul Pilot = 1\n"
	"f PositionX = 100.0\nf PositionY = 100.0\nst CSVFile = \"Werewolf\"\n\n"
	"[Warrior2]\nst Profile = \"PMWGreen\"\nst Brain = \"mc2_03_dred\"\nl NumCells = 3\nl NumStaticVars = 0\n\n"
	"[Part2]\nul ObjectNumber = 247\nb PlayerPart = FALSE\nc TeamID = 1\nc CommanderID = 1\nul Pilot = 2\n"
	"f PositionX = 200.0\nf PositionY = 100.0\nst CSVFile = \"Flea\"\n\n"
	"[Warrior3]\nst Profile = \"PMWGreen\"\nst Brain = \"mc2_03_dred\"\nl NumCells = 3\nl NumStaticVars = 0\n\n"
	"[Warrior3Cell0]\nl Cell = 2\nl MemType = 1\nf Value = 150.0\n\n"
	"[Part3]\nul ObjectNumber = 247\nb PlayerPart = FALSE\nc TeamID = 1\nc CommanderID = 1\nul Pilot = 3\n"
	"f PositionX = 5000.0\nf PositionY = -3000.0\nst CSVFile = \"Flea\"\n\n"
	"[Commander0Group:0]\nl[12] Mates = 1,0,0,0,0,0,0,0,0,0,0,0,\n\n"
	"[Commander1Group:0]\nl[12] Mates = 2,3,0,0,0,0,0,0,0,0,0,0,\n\n"
	"[MissionSettings]\nst MissionName = \"Ambush\"\nb MissionNameUseResourceString = TRUE\n"
	"ul MissionNameResourceStringID = 57003\nst Blurb = \"Old\"\nb BlurbUseResourceString = TRUE\n"
	"st Blurb2 = \"Old\"\nb Blurb2UseResourceString = TRUE\nf DropWeightLimit = 190.0\n"
	"l ResourcePoints = 16000\nl AdditionalCBills = 500\nf TimeLimit = 600.000000\n\n"
	"[Team0Objectives]\nul NumObjectives = 2\n\n"
	"[Team0Objective0]\nst Title = \"Old\"\nb TitleUseResourceString = TRUE\nst Description = \"Old\"\n"
	"b DescriptionUseResourceString = TRUE\nul Priority = 2\nul ResourcePoints = 7000\nb DisplayMarker = FALSE\n"
	"b PreviousPrimaryObjectiveMustBeComplete = TRUE\nb AllPreviousPrimaryObjectivesMustBeComplete = TRUE\n"
	"b HiddenTrigger = TRUE\nb ActivateOnFlag = TRUE\nst ActivateFlagID = \"7\"\nb ResetStatusOnFlag = TRUE\n"
	"f MarkerX = 0.0\nf MarkerY = 0.0\nul NumConditions = 2\nul NumActions = 1\n\n"
	"[Team0Objective0Condition0]\nul ConditionSpecies = 4\n\n"
	"[Team0Objective1]\nst Title = \"Gone\"\n\n"
	"[Team0Objective1Condition0]\nul ConditionSpecies = 4\n\n"
	"[Team1Objectives]\nul NumObjectives = 0\n\n"
	"[Script]\nst ScenarioScript = \"mc2_03\"\n\n"
	"FITend \n";

bool has(const std::string& text, const std::string& what)
{
	return text.find(what) != std::string::npos;
}

// the text of one [block], without the following block
std::string block(const std::string& text, const std::string& name)
{
	const size_t start = text.find("[" + name + "]");
	if (start == std::string::npos)
		return "";
	const size_t end = text.find("\n[", start + 1);
	return text.substr(start, end == std::string::npos ? std::string::npos : end - start);
}

MercContract testContract()
{
	MercState state;
	MercContract c = mercRollContract(state, testWorld(), 0);
	c.title = "Hold the line";
	c.pay = 90000;
	c.dropWeight = 200;
	c.resourcePoints = 12000;
	// the tests of the mission file say which job they build
	c.job = MERC_JOB_ASSAULT;
	c.rain = false;
	return c;
}

// a world with everything a job can ask for, and ground to match
MercWorld jobWorld()
{
	MercWorld w = testWorld();
	w.garrison = mercParseUnits("v123:Vedette,45:Werewolf");
	w.civilians = mercParseUnits("v219:Ambulance");
	w.garrisonCommander = "Lieutenant Sandoval";
	return w;
}

MercStart jobStart()
{
	MercStart start;
	REQUIRE(mercParseStart("0,0,4000,0,3000,-900", start));
	return start;
}

MercSpot spotAt(float x, float y)
{
	MercSpot spot;
	spot.x = x;
	spot.y = y;
	return spot;
}

// the first state from `from` on whose slot 0 rolls this job
MercState stateRolling(MercJob job, long from = 0)
{
	MercState state;
	for (state.contractsDone = from; state.contractsDone < from + 400; state.contractsDone++)
		if (mercRollContract(state, jobWorld(), 0).job == job)
			return state;
	FAIL("no contract rolled the job");
	return state;
}

} // namespace

TEST_SUITE("Merc")
{
	TEST_CASE("units and lists parse, skipping bad entries")
	{
		const std::vector<MercUnit> u = mercParseUnits("48:Raven, 46:Wolfhound,bad,:Zeus");
		REQUIRE(u.size() == 2);
		CHECK(u[0].objectNumber == 48);
		CHECK(u[0].csvFile == "Raven");
		CHECK(u[1].csvFile == "Wolfhound");
		CHECK(mercParseUnits("").empty());

		const std::vector<std::string> l = mercParseList("mc2_02, mc2_05,");
		REQUIRE(l.size() == 2);
		CHECK(l[1] == "mc2_05");
	}

	TEST_CASE("a jump needs enough licences and somewhere else to go")
	{
		std::vector<MercWorld> worlds(3);
		worlds[1].requiredLicences = 1;
		worlds[2].requiredLicences = 2;
		MercState s;
		CHECK_FALSE(mercCanJump(s, worlds, 0));	// already there
		CHECK_FALSE(mercCanJump(s, worlds, 1));
		s.licences = 1;
		CHECK(mercCanJump(s, worlds, 1));
		CHECK_FALSE(mercCanJump(s, worlds, 2));
		CHECK_FALSE(mercCanJump(s, worlds, -1));
		CHECK_FALSE(mercCanJump(s, worlds, 3));
	}

	TEST_CASE("each champion gives one licence")
	{
		MercWorld w;
		w.tier = 1;
		w.champions = mercParseUnits("51:Atlas");
		MercState s;
		CHECK(mercChampionAvailable(s, w));
		mercChampionBeaten(s, w);
		CHECK(s.licences == 1);
		CHECK_FALSE(mercChampionAvailable(s, w));
		mercChampionBeaten(s, w);
		CHECK(s.licences == 1);

		w.champions.clear();
		s.licences = 0;
		CHECK_FALSE(mercChampionAvailable(s, w));
	}

	TEST_CASE("contract rolls depend only on the state and slot")
	{
		const MercWorld w = testWorld();
		MercState s;
		s.seed = 1234;
		s.contractsDone = 3;
		const MercContract a = mercRollContract(s, w, 0);
		const MercContract b = mercRollContract(s, w, 0);
		CHECK(a.fileName == b.fileName);
		CHECK(a.title == b.title);
		REQUIRE(a.lance.size() == b.lance.size());
		for (size_t i = 0; i < a.lance.size(); i++)
			CHECK(a.lance[i].csvFile == b.lance[i].csvFile);

		// a board changes as jobs get done
		bool changed = false;
		for (long done = 4; done < 40 && !changed; done++) {
			s.contractsDone = done;
			const MercContract c = mercRollContract(s, w, 0);
			changed = c.fileName != a.fileName || c.title != a.title || c.pay != a.pay;
		}
		CHECK(changed);
	}

	TEST_CASE("the board's third slot is the champion until beaten")
	{
		const MercWorld w = testWorld();
		MercState s;
		s.licences = 1;		// tier 2 world: its champion is still open
		const MercContract champ = mercRollContract(s, w, 2);
		CHECK(champ.champion);
		CHECK(has(champ.title, "Iron Duke"));
		CHECK(champ.lance.size() == w.champions.size());

		s.licences = 2;
		CHECK_FALSE(mercRollContract(s, w, 2).champion);
		CHECK_FALSE(mercRollContract(s, w, 0).champion);
	}

	TEST_CASE("higher tiers pay more and bring more")
	{
		MercWorld low = testWorld();
		low.tier = 1;
		MercWorld high = testWorld();
		high.tier = 3;
		MercState s;
		const MercContract a = mercRollContract(s, low, 0);
		const MercContract b = mercRollContract(s, high, 0);
		CHECK(b.pay > a.pay);
		CHECK(b.lance.size() > a.lance.size());
		CHECK(b.dropWeight > a.dropWeight);
	}

	TEST_CASE("the rival comes when due, and stops after three defeats")
	{
		const MercRival r = testRival();
		MercState s;
		CHECK_FALSE(mercRivalDue(s, r));
		s.contractsDone = 2;
		CHECK(mercRivalDue(s, r));

		mercRivalBeaten(s);
		CHECK_FALSE(mercRivalDue(s, r));
		s.contractsDone = s.rivalNextFight;
		CHECK(mercRivalDue(s, r));

		mercRivalBeaten(s);
		s.contractsDone = s.rivalNextFight;
		mercRivalBeaten(s);
		s.contractsDone = s.rivalNextFight + 100;
		CHECK(s.rivalLosses == MERC_RIVAL_FIGHTS_TO_END);
		CHECK_FALSE(mercRivalDue(s, r));

		// a campaign file with no rival
		MercState t;
		t.contractsDone = 50;
		CHECK_FALSE(mercRivalDue(t, MercRival()));
	}

	TEST_CASE("the rival rises whoever wins, and remembers where")
	{
		MercState s;
		s.world = 1;
		mercRivalBeaten(s);
		CHECK(s.rivalRank == 1);
		CHECK(s.rivalLosses == 1);
		CHECK(s.rivalWins == 0);
		CHECK(s.rivalLastWorld == 1);

		s.world = 0;
		mercRivalWon(s);
		CHECK(s.rivalRank == 2);
		CHECK(s.rivalWins == 1);
		CHECK(s.rivalLosses == 1);	// their win does not bring the end closer
		CHECK(s.rivalLastWorld == 0);
		CHECK(s.rivalNextFight == s.contractsDone + MERC_RIVAL_COOLDOWN);
	}

	TEST_CASE("the rival's fight grows with rank and is the same for the same state")
	{
		const std::vector<MercWorld> worlds = {testWorld()};
		const MercRival r = testRival();
		MercState s;
		const MercContract first = mercRollRivalContract(s, worlds, r, 1);
		CHECK(first.rival);
		CHECK_FALSE(first.champion);
		CHECK(first.fileName.rfind("merc_c1_", 0) == 0);
		CHECK(has(first.title, "Vane"));
		REQUIRE_FALSE(first.lance.empty());
		CHECK(first.lance[0].csvFile == "Wolfhound");

		const MercContract again = mercRollRivalContract(s, worlds, r, 1);
		CHECK(again.map == first.map);
		CHECK(again.lance.size() == first.lance.size());

		s.rivalRank = 2;
		const MercContract later = mercRollRivalContract(s, worlds, r, 1);
		CHECK(later.lance[0].csvFile == "Zeus");
		CHECK(later.lance.size() > first.lance.size());
		CHECK(later.pay > first.pay);
		CHECK(later.pilotProfile != first.pilotProfile);

		// past the end of the rides: the last one
		s.rivalRank = 40;
		CHECK(mercRollRivalContract(s, worlds, r, 1).lance[0].csvFile == "Madcat");
	}

	TEST_CASE("the rival's taunt remembers the last fight")
	{
		std::vector<MercWorld> worlds = {testWorld(), testWorld()};
		worlds[1].name = "Galatea";
		const MercRival r = testRival();

		MercState s;
		const std::string introduction = mercRollRivalContract(s, worlds, r, 1).blurb;
		CHECK(has(introduction, "Black Lanterns"));

		mercRivalBeaten(s);		// on world 0, Tarsus
		const std::string lost = mercRollRivalContract(s, worlds, r, 1).blurb;
		CHECK(has(lost, "Tarsus"));
		CHECK(lost != introduction);

		MercState t;
		mercRivalWon(t);
		const std::string won = mercRollRivalContract(t, worlds, r, 1).blurb;
		CHECK(has(won, "Tarsus"));
		CHECK(won != lost);

		// you jumped: the rival followed you
		s.world = 1;
		CHECK(has(mercRollRivalContract(s, worlds, r, 1).blurb, "followed"));
	}

	TEST_CASE("the last fight says so and pays best")
	{
		const std::vector<MercWorld> worlds = {testWorld()};
		const MercRival r = testRival();
		MercState s;
		s.rivalRank = 2;
		s.rivalLosses = 1;
		s.rivalLastWorld = 0;
		const MercContract before = mercRollRivalContract(s, worlds, r, 1);
		s.rivalLosses = MERC_RIVAL_FIGHTS_TO_END - 1;
		const MercContract last = mercRollRivalContract(s, worlds, r, 1);
		CHECK(last.pay > before.pay);
		CHECK(has(last.blurb, "last"));
	}

	TEST_CASE("the board's news line tracks the rivalry")
	{
		const MercRival r = testRival();
		MercState s;
		CHECK(mercRivalNews(s, r).empty());
		CHECK(mercRivalNews(s, MercRival()).empty());
		mercRivalBeaten(s);
		const std::string news = mercRivalNews(s, r);
		CHECK(has(news, "Vane"));
		CHECK(has(news, mercRivalRankName(1)));
		s.rivalLosses = MERC_RIVAL_FIGHTS_TO_END;
		CHECK(has(mercRivalNews(s, r), "retired"));
	}

	TEST_CASE("a contract names its terrain")
	{
		const MercContract c = mercRollContract(MercState(), testWorld(), 1);
		CHECK(mercIsContractName(c.fileName));
		CHECK(mercContractMap(c.fileName) == c.map);
		CHECK(mercContractMap("merc_c1_mc2_17") == "mc2_17");
		CHECK(mercContractMap("mc2_17") == "");
		CHECK_FALSE(mercIsContractName("mc2_17"));
		CHECK_FALSE(mercIsContractName("merc_c1_"));
	}

	TEST_CASE("repair bills grow with damage and size and are never negative")
	{
		CHECK(mercRepairBill(0.0f, 50) == 0);
		CHECK(mercRepairBill(-1.0f, 50) == 0);
		CHECK(mercRepairBill(0.5f, 50) > 0);
		CHECK(mercRepairBill(1.0f, 50) > mercRepairBill(0.5f, 50));
		CHECK(mercRepairBill(0.5f, 100) > mercRepairBill(0.5f, 50));
		CHECK(mercRepairBill(2.0f, 50) == mercRepairBill(1.0f, 50));
	}

	TEST_CASE("repairs never ground a company: no debt, and a stake for one with no mechs")
	{
		CHECK(mercCBillsAfterJob(50000, 10000, true) == 40000);
		CHECK(mercCBillsAfterJob(5000, 10000, true) == 0);
		// no mechs left, and not enough to buy one
		CHECK(mercCBillsAfterJob(5000, 10000, false) == MERC_GROUNDED_STAKE);
		CHECK(mercCBillsAfterJob(MERC_GROUNDED_STAKE + 500, 0, false) == MERC_GROUNDED_STAKE + 500);
	}

	TEST_CASE("building a contract keeps the terrain and player, replaces the rest")
	{
		const MercContract c = testContract();
		const std::string fit = mercBuildContractFit(kSource, c);
		REQUIRE_FALSE(fit.empty());
		CHECK(fit.rfind("FITini", 0) == 0);
		CHECK(has(fit, "FITend"));
		CHECK(has(fit, "[Water]"));

		const std::string player = block(fit, "Part1");
		CHECK(has(player.c_str(), "b PlayerPart = TRUE"));
		CHECK(has(player.c_str(), "Werewolf"));

		// old enemies, their brains and the mission's own script are gone
		CHECK_FALSE(has(fit, "Flea"));
		CHECK_FALSE(has(fit, "mc2_03_dred"));
		CHECK_FALSE(has(fit, "f Value = 150.0\n"));
		CHECK(has(block(fit, "Warrior2").c_str(), "l NumCells = 3"));
		CHECK(has(block(fit, "Warrior2Cell0").c_str(), "l Cell = 2"));
		CHECK(block(fit, "Warrior1Cell0").empty());
		CHECK_FALSE(has(fit, "mc2_03\""));
		CHECK(has(block(fit, "Script").c_str(), "mc2_gencon"));

		const long total = 1 + static_cast<long>(c.lance.size());
		CHECK(has(block(fit, "Parts").c_str(), ("NumParts = " + std::to_string(total)).c_str()));
		CHECK(has(block(fit, "Warriors").c_str(), ("NumWarriors = " + std::to_string(total)).c_str()));
		for (long i = 2; i <= total; i++) {
			const std::string part = block(fit, "Part" + std::to_string(i));
			REQUIRE_FALSE(part.empty());
			CHECK(has(part.c_str(), "b PlayerPart = FALSE"));
			CHECK(has(part.c_str(), "c TeamID = 1"));
			CHECK(has(part.c_str(), ("ul Pilot = " + std::to_string(i)).c_str()));
			CHECK(has(part.c_str(), c.lance[static_cast<size_t>(i - 2)].csvFile.c_str()));
			CHECK(has(block(fit, "Warrior" + std::to_string(i)).c_str(), "merc_enemy"));
		}
	}

	TEST_CASE("enemies start at the spot farthest from the player, marked for them")
	{
		const std::string fit = mercBuildContractFit(kSource, testContract());
		CHECK(has(block(fit, "Part2").c_str(), "PositionX = 5000"));
		CHECK(has(block(fit, "Part2").c_str(), "PositionY = -3000"));
		const std::string obj = block(fit, "Team0Objective0");
		CHECK(has(obj.c_str(), "b DisplayMarker = TRUE"));
		CHECK(has(obj.c_str(), "MarkerX = 5000"));
		CHECK(has(obj.c_str(), "MarkerY = -3000"));
	}

	TEST_CASE("the lance is spread out around its start")
	{
		MercContract c = testContract();
		c.lance = mercParseUnits("48:Raven,46:Wolfhound,16:Hunchback,58:Zeus");
		const std::string fit = mercBuildContractFit(kSource, c);
		const std::string a = block(fit, "Part2"), b = block(fit, "Part3");
		const auto line = [](const std::string& s, const char* key) {
			const size_t at = s.find(key);
			return s.substr(at, s.find('\n', at) - at);
		};
		CHECK((line(a, "PositionX") != line(b, "PositionX") || line(a, "PositionY") != line(b, "PositionY")));
	}

	TEST_CASE("a start pair parses from four numbers and nothing else")
	{
		MercStart s;
		CHECK(mercParseStart("-1344.0,1002.7, -2112.0,3221.3", s));
		CHECK(s.playerX == doctest::Approx(-1344.0f));
		CHECK(s.playerY == doctest::Approx(1002.7f));
		CHECK(s.enemyX == doctest::Approx(-2112.0f));
		CHECK(s.enemyY == doctest::Approx(3221.3f));
		CHECK_FALSE(mercParseStart("", s));
		CHECK_FALSE(mercParseStart("1,2,3", s));
		CHECK_FALSE(mercParseStart("1,2,3,x", s));
		CHECK_FALSE(mercParseStart("1,2,3,4,5", s));
	}

	TEST_CASE("the start picked depends only on the state and slot, and moves between jobs")
	{
		MercState state;
		CHECK(mercPickStart(state, 0, 0) == -1);
		CHECK(mercPickStart(state, 0, -3) == -1);
		CHECK(mercPickStart(state, 0, 1) == 0);
		std::vector<long> seen;
		for (long done = 0; done < 12; done++) {
			state.contractsDone = done;
			const long pick = mercPickStart(state, 1, 16);
			CHECK(pick >= 0);
			CHECK(pick < 16);
			CHECK(pick == mercPickStart(state, 1, 16));
			if (std::find(seen.begin(), seen.end(), pick) == seen.end())
				seen.push_back(pick);
		}
		CHECK(seen.size() >= 4);
	}

	TEST_CASE("a start pair moves both sides, the marker and the camera")
	{
		std::string source = kSource;
		source.replace(source.find("[Water]"), 0,
			"[Cameras]\nf ProjectionAngle = 41.5\nf PositionX = 100.0\nf PositionY = 100.0\n\n");
		MercStart start;
		start.playerX = 1000.0f;
		start.playerY = 2000.0f;
		start.enemyX = 3000.0f;
		start.enemyY = -500.0f;
		const std::string fit = mercBuildContractFit(source, testContract(), &start);
		const auto number = [](const std::string& s, const char* key) {
			const size_t at = s.find(key);
			REQUIRE(at != std::string::npos);
			return static_cast<float>(atof(s.c_str() + s.find('=', at) + 1));
		};
		const std::string player = block(fit, "Part1");
		CHECK(std::fabs(number(player, "PositionX") - 1000.0f) <= 200.0f);
		CHECK(std::fabs(number(player, "PositionY") - 2000.0f) <= 200.0f);
		CHECK(has(block(fit, "Part2").c_str(), "PositionX = 3000"));
		CHECK(has(block(fit, "Part2").c_str(), "PositionY = -500"));
		const std::string obj = block(fit, "Team0Objective0");
		CHECK(has(obj.c_str(), "MarkerX = 3000"));
		CHECK(has(obj.c_str(), "MarkerY = -500"));
		const std::string cam = block(fit, "Cameras");
		CHECK(number(cam, "PositionX") == doctest::Approx(1000.0f));
		CHECK(number(cam, "PositionY") == doctest::Approx(2000.0f));
		CHECK(has(cam.c_str(), "ProjectionAngle"));
	}

	TEST_CASE("with a start pair the player's units stand apart")
	{
		// a second player unit: the source's first enemy changes sides
		std::string source = kSource;
		const size_t part2 = source.find("[Part2]");
		source.replace(source.find("PlayerPart = FALSE", part2), 18, "PlayerPart = TRUE");
		MercStart start;
		start.playerX = 1000.0f;
		start.playerY = 2000.0f;
		start.enemyX = 3000.0f;
		start.enemyY = -500.0f;
		const std::string fit = mercBuildContractFit(source, testContract(), &start);
		const auto line = [](const std::string& s, const char* key) {
			const size_t at = s.find(key);
			return s.substr(at, s.find('\n', at) - at);
		};
		const std::string a = block(fit, "Part1"), b = block(fit, "Part2");
		CHECK(has(a.c_str(), "PlayerPart = TRUE"));
		CHECK(has(b.c_str(), "PlayerPart = TRUE"));
		CHECK((line(a, "PositionX") != line(b, "PositionX") || line(a, "PositionY") != line(b, "PositionY")));
	}

	TEST_CASE("a unit marked v is a vehicle")
	{
		const std::vector<MercUnit> units = mercParseUnits("v219:Ambulance,45:Werewolf, v0:Bad,v:None");
		REQUIRE(units.size() == 2);
		CHECK(units[0].vehicle);
		CHECK(units[0].objectNumber == 219);
		CHECK(units[0].csvFile == "Ambulance");
		CHECK_FALSE(units[1].vehicle);
	}

	TEST_CASE("a start can carry a place for bystanders")
	{
		MercStart s;
		CHECK(mercParseStart("1,2,3,4", s));
		CHECK_FALSE(s.hasNpc);
		CHECK(mercParseStart("1,2,3,4,5.5,-6", s));
		CHECK(s.hasNpc);
		CHECK(s.npcX == doctest::Approx(5.5f));
		CHECK(s.npcY == doctest::Approx(-6.0f));
		CHECK_FALSE(mercParseStart("1,2,3,4,5,6,7", s));
	}

	TEST_CASE("some jobs have a garrison or civilians, and the fight itself is unchanged")
	{
		MercWorld plain = testWorld();
		plain.champions.clear();
		MercWorld busy = plain;
		busy.garrison = mercParseUnits("v123:Vedette,45:Werewolf");
		busy.civilians = mercParseUnits("v219:Ambulance,v150:CargoTruck");
		long withGarrison = 0, withCivilians = 0, quiet = 0;
		MercState state;
		for (long done = 0; done < 40; done++) {
			state.contractsDone = done;
			const MercContract a = mercRollContract(state, plain, 0), b = mercRollContract(state, busy, 0);
			CHECK(a.garrison.empty());
			CHECK(a.civilians.empty());
			CHECK(a.title == b.title);
			CHECK(a.map == b.map);
			CHECK(a.pay == b.pay);
			CHECK(a.lance.size() == b.lance.size());
			CHECK(b.garrison.size() <= 3);
			CHECK(b.civilians.size() <= 4);
			const MercContract again = mercRollContract(state, busy, 0);
			CHECK(again.garrison.size() == b.garrison.size());
			CHECK(again.civilians.size() == b.civilians.size());
			CHECK(again.blurb == b.blurb);
			withGarrison += b.garrison.empty() ? 0 : 1;
			withCivilians += b.civilians.empty() ? 0 : 1;
			quiet += (b.garrison.empty() && b.civilians.empty()) ? 1 : 0;
			if (!b.garrison.empty())
				CHECK(has(b.blurb, "garrison"));
			if (!b.civilians.empty())
				CHECK(has(b.blurb, "ivilian"));
		}
		CHECK(withGarrison >= 5);
		CHECK(withCivilians >= 5);
		CHECK(quiet >= 5);
	}

	TEST_CASE("a licence fight and the rival's fight are duels: nobody else is there")
	{
		MercWorld w = testWorld();
		w.garrison = mercParseUnits("v123:Vedette");
		w.civilians = mercParseUnits("v219:Ambulance");
		MercState state;
		for (long done = 0; done < 20; done++) {
			state.contractsDone = done;
			const MercContract champion = mercRollContract(state, w, 2);
			REQUIRE(champion.champion);
			CHECK(champion.garrison.empty());
			CHECK(champion.civilians.empty());
			const MercContract fight = mercRollRivalContract(state, {w}, testRival(), 1);
			CHECK(fight.garrison.empty());
			CHECK(fight.civilians.empty());
		}
	}

	TEST_CASE("bystanders stand at their place, on the player's side but not under orders")
	{
		MercContract c = testContract();
		c.lance = mercParseUnits("48:Raven,46:Wolfhound");
		c.garrison = mercParseUnits("45:Werewolf");
		c.civilians = mercParseUnits("v219:Ambulance,v150:CargoTruck");
		MercStart start;
		CHECK(mercParseStart("1000,2000,3000,-500,3600,-900", start));
		const std::string fit = mercBuildContractFit(kSource, c, &start);
		// one player, two enemies, three bystanders
		CHECK(has(fit, "ul NumWarriors = 6"));
		CHECK(has(fit, "ul NumParts = 6"));
		const auto number = [](const std::string& s, const char* key) {
			const size_t at = s.find(key);
			REQUIRE(at != std::string::npos);
			return static_cast<float>(atof(s.c_str() + s.find('=', at) + 1));
		};
		for (int part = 4; part <= 6; part++) {
			const std::string p = block(fit, "Part" + std::to_string(part));
			CHECK(has(p, "b PlayerPart = FALSE"));
			CHECK(has(p, "c TeamID = 0"));
			CHECK(has(p, "c CommanderID = 2"));
			CHECK(std::fabs(number(p, "PositionX") - 3600.0f) <= 200.0f);
			CHECK(std::fabs(number(p, "PositionY") + 900.0f) <= 200.0f);
			CHECK_FALSE(block(fit, "Warrior" + std::to_string(part)).empty());
		}
		const std::string mech = block(fit, "Part4"), truck = block(fit, "Part5");
		CHECK(has(mech, "st CSVFile = \"Werewolf\""));
		CHECK(has(mech, "ul ControlDataType = 1"));
		CHECK(has(truck, "st CSVFile = \"Ambulance\""));
		CHECK(has(truck, "ul ControlDataType = 2"));
		CHECK(has(truck, "st ObjectProfile = \"pv20500\""));
		CHECK(has(block(fit, "Commander2Group:0"), "Mates = 4,5,6,0"));
		// the garrison waits for the link-up; civilians have nothing to fight with
		CHECK(has(block(fit, "Warrior4"), "st Brain = \"merc_garrison\""));
		CHECK(has(block(fit, "Warrior5"), "st Brain = \"dredattack01\""));
		CHECK(has(block(fit, "Team0Objectives"), "ul NumObjectives = 3"));
		const std::string link = block(fit, "Team0Objective1");
		CHECK(has(link, "ul Priority = 2"));
		CHECK(has(link, "MarkerX = 3600"));
		CHECK(has(link, "ul ResourcePoints = 9000"));
		const std::string reach = block(fit, "Team0Objective1Condition0");
		CHECK(has(reach, "MoveAnyUnitToArea"));
		CHECK(has(reach, "TargetCenterX = 3600"));
		CHECK(has(reach, "TargetCenterY = -900"));
		// the job itself is still the first objective and the only primary one
		CHECK(has(block(fit, "Team0Objective0"), "ul Priority = 1"));
		CHECK(has(block(fit, "Team0Objective0Condition0"), "DestroyAllEnemyUnits"));

		// civilians alone: nobody to link up with
		c.garrison.clear();
		const std::string quiet = mercBuildContractFit(kSource, c, &start);
		CHECK(has(block(quiet, "Team0Objectives"), "ul NumObjectives = 2"));
		CHECK(has(block(quiet, "Team0Objective1"), "Return to the drop zone"));
		CHECK(has(block(quiet, "Commander2Group:0"), "Mates = 4,5,0"));
		// the enemy's own group is untouched
		CHECK(has(block(fit, "Commander1Group:0"), "Mates = 2,3,0"));
	}

	TEST_CASE("a spot is two numbers and a voice is a name and a line")
	{
		MercSpot spot;
		CHECK(mercParseSpot("120.5, -340", spot));
		CHECK(spot.x == doctest::Approx(120.5f));
		CHECK(spot.y == doctest::Approx(-340.0f));
		CHECK_FALSE(mercParseSpot("120.5", spot));
		CHECK_FALSE(mercParseSpot("1,2,3", spot));
		CHECK_FALSE(mercParseSpot("abc,def", spot));
		CHECK_FALSE(mercParseSpot("1,2,", spot));
		CHECK_FALSE(mercParseSpot("nan,2", spot));
		CHECK_FALSE(mercParseSpot("1,inf", spot));
		MercStart start;
		CHECK_FALSE(mercParseStart("1,2,3,4,", start));
		CHECK_FALSE(mercParseStart("1,2,3,4,5,6,7", start));
		MercVoice voice;
		CHECK(mercParseVoice("Old Benno| Third lance this month, and it is only Tuesday.", voice));
		CHECK(voice.name == "Old Benno");
		CHECK(voice.line == "Third lance this month, and it is only Tuesday.");
		CHECK_FALSE(mercParseVoice("no bar here", voice));
		CHECK_FALSE(mercParseVoice("|a line with nobody to say it", voice));
		CHECK_FALSE(mercParseVoice("Somebody|", voice));
	}

	TEST_CASE("crowds are a few civilians at a few quiet spots, the same every time")
	{
		MercWorld w = testWorld();
		w.champions.clear();
		w.civilians = mercParseUnits("v219:Ambulance,v150:CargoTruck,v181:Jeep");
		for (const char* text : {"Ann|One.", "Bo|Two.", "Cy|Three.", "Di|Four."}) {
			MercVoice voice;
			REQUIRE(mercParseVoice(text, voice));
			w.locals.push_back(voice);
		}
		MercStart start;
		REQUIRE(mercParseStart("0,0,3000,0,2000,1200", start));
		// one on the enemy, one where the lance would set its local off at once,
		// one on the bystanders, five free
		std::vector<MercSpot> spots;
		for (const char* text : {"3100,100", "450,0", "2100,1300", "-2000,0", "0,2500", "0,-2500", "1500,-1500", "-1500,1500"}) {
			MercSpot spot;
			REQUIRE(mercParseSpot(text, spot));
			spots.push_back(spot);
		}
		long sizes[4] = {0, 0, 0, 0}, moving = 0;
		MercState state;
		for (long done = 0; done < 30; done++) {
			state.contractsDone = done;
			const MercContract c = mercRollContract(state, w, 0);
			const std::vector<MercCrowd> crowds = mercRollCrowds(state, w, c, 0, start, spots);
			const std::vector<MercCrowd> again = mercRollCrowds(state, w, c, 0, start, spots);
			REQUIRE(crowds.size() >= 1);
			REQUIRE(crowds.size() <= 3);
			REQUIRE(again.size() == crowds.size());
			sizes[crowds.size()]++;
			for (size_t i = 0; i < crowds.size(); i++) {
				const MercCrowd& crowd = crowds[i];
				CHECK(crowd.x == again[i].x);
				CHECK(crowd.voice.name == again[i].voice.name);
				CHECK(crowd.units.size() >= 1);
				CHECK(crowd.units.size() <= 3);
				for (const MercCivilian& civilian : crowd.units) {
					CHECK(civilian.unit.vehicle);
					moving += civilian.brain == "dredattack01" ? 0 : 1;
				}
				// clear of the fight, the player's start and the bystanders
				CHECK(std::hypot(crowd.x - 3000.0f, crowd.y) >= MERC_CROWD_FROM_ENEMY);
				CHECK(std::hypot(crowd.x, crowd.y) >= MERC_CROWD_CLEARANCE);
				CHECK(std::hypot(crowd.x - 2000.0f, crowd.y - 1200.0f) >= MERC_CROWD_CLEARANCE);
				CHECK_FALSE(crowd.voice.line.empty());
				for (size_t k = 0; k < i; k++) {
					CHECK((crowds[k].x != crowd.x || crowds[k].y != crowd.y));
					CHECK(crowds[k].voice.name != crowd.voice.name);
				}
			}
		}
		// the number changes from job to job, and some of them are driving about
		CHECK(sizes[1] > 0);
		CHECK(sizes[2] > 0);
		CHECK(sizes[3] > 0);
		CHECK(moving > 10);

		// nowhere to be, nobody to be there, or a duel: no crowds
		const MercContract job = mercRollContract(state, w, 0);
		CHECK(mercRollCrowds(state, w, job, 0, start, {}).empty());
		CHECK(mercRollCrowds(state, w, job, 0, start, {spots[0], spots[1], spots[2]}).empty());
		MercContract duel = job;
		duel.rival = true;
		CHECK(mercRollCrowds(state, w, duel, 0, start, spots).empty());
		MercWorld empty = w;
		empty.civilians.clear();
		CHECK(mercRollCrowds(state, empty, job, 0, start, spots).empty());
		// without locals the civilians are still there, with nothing to say
		MercWorld silent = w;
		silent.locals.clear();
		const std::vector<MercCrowd> mute = mercRollCrowds(state, silent, job, 0, start, spots);
		REQUIRE_FALSE(mute.empty());
		CHECK(mute[0].voice.name.empty());
	}

	TEST_CASE("a crowd stands at its spot, in grey, and its local speaks when the lance comes by")
	{
		MercContract c = testContract();
		c.lance = mercParseUnits("48:Raven,46:Wolfhound");
		MercCrowd crowd;
		crowd.x = -1500.0f;
		crowd.y = 700.0f;
		const auto civilian = [](const char* unit, const char* brain) {
			MercCivilian c;
			c.unit = mercParseUnits(unit)[0];
			if (brain)
				c.brain = brain;
			return c;
		};
		crowd.units = {civilian("v181:Jeep", "merc_civ_rounds"), civilian("v150:CargoTruck", "merc_civ_shuttle")};
		crowd.voice.name = "Old Benno";
		crowd.voice.line = "Mind the \"good\" fence.";
		MercCrowd quiet;
		quiet.x = 900.0f;
		quiet.y = 900.0f;
		quiet.units = {civilian("v219:Ambulance", nullptr)};	// parked unless told otherwise
		c.crowds = {crowd, quiet};
		MercStart start;
		REQUIRE(mercParseStart("1000,2000,3000,-500", start));
		const std::string fit = mercBuildContractFit(kSource, c, &start);
		// one player, two enemies, three civilians
		CHECK(has(fit, "ul NumWarriors = 6"));
		CHECK(has(fit, "ul NumParts = 6"));
		const std::string jeep = block(fit, "Part4"), truck = block(fit, "Part5"), ambulance = block(fit, "Part6");
		CHECK(has(jeep, "st CSVFile = \"Jeep\""));
		CHECK(has(jeep, "c TeamID = 0"));
		CHECK(has(jeep, "c CommanderID = 2"));
		CHECK(has(jeep, "f PositionX = -1500.0"));
		CHECK(has(jeep, "f PositionY = 700.0"));
		CHECK(has(jeep, "ul BaseColor = -3618616"));
		CHECK(has(truck, "f PositionX = -1372.0"));
		CHECK(has(ambulance, "f PositionX = 900.0"));
		CHECK(has(block(fit, "Warrior4"), "st Brain = \"merc_civ_rounds\""));
		CHECK(has(block(fit, "Warrior5"), "st Brain = \"merc_civ_shuttle\""));
		CHECK(has(block(fit, "Warrior6"), "st Brain = \"dredattack01\""));
		// each crowd is its own group
		CHECK(has(block(fit, "Commander2Group:0"), "Mates = 4,5,0"));
		CHECK(has(block(fit, "Commander2Group:1"), "Mates = 6,0"));
		// one hidden place to walk to: the crowd with nobody to speak has none
		CHECK(has(block(fit, "Team0Objectives"), "ul NumObjectives = 3"));
		const std::string talk = block(fit, "Team0Objective1");
		CHECK(has(talk, "b HiddenTrigger = TRUE"));
		// marked on the map, though it is not in the list of objectives
		CHECK(has(talk, "b DisplayMarker = TRUE"));
		CHECK(has(talk, "ul Priority = 2"));
		CHECK(has(talk, "ul ResourcePoints = 0"));
		CHECK(has(talk, "ul NumActions = 1"));
		const std::string reach = block(fit, "Team0Objective1Condition0");
		CHECK(has(reach, "MoveAnyUnitToArea"));
		CHECK(has(reach, "TargetCenterX = -1500.0"));
		CHECK(has(reach, "TargetRadius = 300.0"));
		const std::string say = block(fit, "Team0Objective1Action0");
		CHECK(has(say, "DisplayTextMessage"));
		CHECK(has(say, "st Message = \"Old Benno: Mind the 'good' fence.\""));
		CHECK(has(block(fit, "Team0Objective2"), "Return to the drop zone"));
		CHECK(block(fit, "Team0Objective3").empty());
		CHECK(has(block(fit, "Team0Objective0"), "b HiddenTrigger = FALSE"));
	}

	TEST_CASE("the garrison's commander and the civilians' leader have names and speak")
	{
		MercWorld w = testWorld();
		w.champions.clear();
		w.garrison = mercParseUnits("v123:Vedette");
		w.civilians = mercParseUnits("v219:Ambulance");
		w.garrisonCommander = "Lieutenant Sandoval";
		w.civilianLeader = "Mayor Karras";
		MercStart start;
		REQUIRE(mercParseStart("1000,2000,3000,-500,3600,-900", start));
		bool sawGarrison = false, sawCivilians = false;
		MercState state;
		for (long done = 0; done < 40; done++) {
			state.contractsDone = done;
			MercContract c = mercRollContract(state, w, 0);
			// as an assault: the other jobs have objectives of their own, tested with them
			c.job = MERC_JOB_ASSAULT;
			// a crowd as well: the garrison's brain watches objective 1, so the link-up stays first
			MercCrowd crowd;
			crowd.units.resize(1);
			crowd.units[0].unit = w.civilians[0];
			crowd.voice.name = "Ann";
			crowd.voice.line = "One.";
			c.crowds.push_back(crowd);
			const std::string fit = mercBuildContractFit(kSource, c, &start);
			REQUIRE_FALSE(fit.empty());
			const std::string first = block(fit, "Team0Objective1");
			if (!c.garrison.empty()) {
				sawGarrison = true;
				CHECK(c.garrisonCommander == "Lieutenant Sandoval");
				CHECK(has(c.blurb, "Lieutenant Sandoval is still holding nearby"));
				CHECK(has(first, "st Title = \"Link up with Lieutenant Sandoval\""));
				CHECK(has(first, "b HiddenTrigger = FALSE"));
				CHECK(has(block(fit, "Team0Objective1Action0"), "st Message = \"Lieutenant Sandoval: "));
				CHECK(has(block(fit, "Team0Objective2Action0"), "st Message = \"Ann: One.\""));
			} else if (!c.civilians.empty()) {
				sawCivilians = true;
				CHECK(c.civilianLeader == "Mayor Karras");
				CHECK(has(first, "b HiddenTrigger = TRUE"));
				CHECK(has(block(fit, "Team0Objective1Condition0"), "TargetCenterX = 3600.0"));
				CHECK(has(block(fit, "Team0Objective1Action0"), "st Message = \"Mayor Karras: "));
			} else {
				CHECK(has(block(fit, "Team0Objective1Action0"), "st Message = \"Ann: One.\""));
			}
		}
		CHECK(sawGarrison);
		CHECK(sawCivilians);
	}

	TEST_CASE("without a place for them there are no bystanders")
	{
		MercContract c = testContract();
		c.garrison = mercParseUnits("45:Werewolf");
		c.civilians = mercParseUnits("v219:Ambulance");
		const long expected = 1 + static_cast<long>(c.lance.size());
		MercStart start;
		CHECK(mercParseStart("1000,2000,3000,-500", start));
		const std::string placed = mercBuildContractFit(kSource, c, &start);
		CHECK(has(placed, ("ul NumParts = " + std::to_string(expected) + "\n").c_str()));
		CHECK_FALSE(has(placed, "Commander2Group"));
		const std::string stock = mercBuildContractFit(kSource, c);
		CHECK(has(stock, ("ul NumParts = " + std::to_string(expected) + "\n").c_str()));
	}

	TEST_CASE("objectives become one paid job with no resource strings")
	{
		MercContract c = testContract();
		const std::string fit = mercBuildContractFit(kSource, c);
		CHECK(has(block(fit, "Team0Objectives").c_str(), "NumObjectives = 2"));
		CHECK_FALSE(has(fit, "Gone"));
		CHECK(has(block(fit, "Team0Objective1"), "Return to the drop zone"));
		CHECK_FALSE(has(fit, "[Team0Objective2]"));
		const std::string obj = block(fit, "Team0Objective0");
		CHECK(has(obj.c_str(), "Hold the line"));
		CHECK(has(obj.c_str(), "b TitleUseResourceString = FALSE"));
		CHECK(has(obj.c_str(), "b DescriptionUseResourceString = FALSE"));
		CHECK(has(obj.c_str(), "ul ResourcePoints = 90000"));
		CHECK(has(obj.c_str(), "ul NumConditions = 1"));
		CHECK(has(obj.c_str(), "ul NumActions = 0"));
		CHECK(has(block(fit, "Team0Objective0Condition0").c_str(), "DestroyAllEnemyUnits"));

		const std::string settings = block(fit, "MissionSettings");
		CHECK(has(settings.c_str(), "Hold the line"));
		CHECK(has(settings.c_str(), "b MissionNameUseResourceString = FALSE"));
		CHECK(has(settings.c_str(), "b BlurbUseResourceString = FALSE"));
		CHECK(has(settings.c_str(), "b Blurb2UseResourceString = FALSE"));
		CHECK(has(settings.c_str(), "f DropWeightLimit = 200"));
		CHECK(has(settings.c_str(), "l ResourcePoints = 12000"));
		CHECK(has(settings.c_str(), "l AdditionalCBills = 0"));
	}

	TEST_CASE("the objective is primary and open, whatever the source's was, with no time limit")
	{
		const std::string fit = mercBuildContractFit(kSource, testContract());
		const std::string obj = block(fit, "Team0Objective0");
		// mc2_11's first objective has Priority 2: with no primary, a mission cannot be won
		CHECK(has(obj.c_str(), "ul Priority = 1"));
		CHECK(has(obj.c_str(), "b PreviousPrimaryObjectiveMustBeComplete = FALSE"));
		CHECK(has(obj.c_str(), "b AllPreviousPrimaryObjectivesMustBeComplete = FALSE"));
		CHECK(has(obj.c_str(), "b HiddenTrigger = FALSE"));
		CHECK(has(obj.c_str(), "b ActivateOnFlag = FALSE"));
		CHECK(has(obj.c_str(), "b ResetStatusOnFlag = FALSE"));
		CHECK(has(block(fit, "MissionSettings").c_str(), "f TimeLimit = -1.000000"));
	}

	TEST_CASE("a walk reaches only connected passable cells")
	{
		// 1 is ground: the left part is cut off from the right by a wall
		const std::vector<uint8_t> grid = {
			1, 1, 0, 1,
			1, 0, 0, 1,
			1, 1, 0, 1,
		};
		const std::vector<uint8_t> reached = mercReachableCells(grid, 4, 3, 0, 0);
		CHECK(reached[0] == 1);
		CHECK(reached[8] == 1);
		CHECK(reached[9] == 1);
		CHECK(reached[2] == 0);
		CHECK(reached[3] == 0);
		CHECK(reached[11] == 0);

		// no diagonal steps
		const std::vector<uint8_t> diagonal = {1, 0, 0, 1};
		CHECK(mercReachableCells(diagonal, 2, 2, 0, 0)[3] == 0);

		// a start off the grid or on a wall reaches nothing
		for (const uint8_t cell : mercReachableCells(grid, 4, 3, 0, 2))
			CHECK(cell == 0);
		for (const uint8_t cell : mercReachableCells(grid, 4, 3, -1, 9))
			CHECK(cell == 0);
	}

	TEST_CASE("the nearest cell is found from anywhere, on the grid or not")
	{
		const std::vector<uint8_t> cells = {
			0, 0, 0, 0,
			0, 0, 0, 1,
			0, 0, 0, 0,
		};
		long row = -1, col = -1;
		CHECK(mercNearestCell(cells, 4, 3, 1, 3, row, col));
		CHECK(row == 1);
		CHECK(col == 3);

		row = col = -1;
		CHECK(mercNearestCell(cells, 4, 3, 2, 0, row, col));
		CHECK(row == 1);
		CHECK(col == 3);

		row = col = -1;
		CHECK(mercNearestCell(cells, 4, 3, -50, 200, row, col));
		CHECK(row == 1);
		CHECK(col == 3);

		const std::vector<uint8_t> none(12, 0);
		CHECK_FALSE(mercNearestCell(none, 4, 3, 1, 1, row, col));
	}

	TEST_CASE("command groups list the new units")
	{
		MercContract c = testContract();
		c.lance = mercParseUnits("48:Raven,46:Wolfhound");
		const std::string fit = mercBuildContractFit(kSource, c);
		CHECK(has(block(fit, "Commander0Group:0").c_str(), "Mates = 1,0,"));
		CHECK(has(block(fit, "Commander1Group:0").c_str(), "Mates = 2,3,0,"));
	}

	TEST_CASE("a mission that cannot be used gives no contract")
	{
		const MercContract c = testContract();
		CHECK(mercBuildContractFit("", c).empty());
		CHECK(mercBuildContractFit("FITini \n[Water]\nFITend \n", c).empty());
		MercContract none = c;
		none.lance.clear();
		CHECK(mercBuildContractFit(kSource, none).empty());
	}

	TEST_CASE("line endings in a stock file are handled")
	{
		std::string crlf;
		for (const char* p = kSource; *p; p++) {
			if (*p == '\n')
				crlf += '\r';
			crlf += *p;
		}
		const std::string fit = mercBuildContractFit(crlf, testContract());
		REQUIRE_FALSE(fit.empty());
		CHECK(has(block(fit, "Part1").c_str(), "Werewolf"));
	}

	TEST_CASE("a contract rolls every kind of job, the same each time")
	{
		const MercWorld w = jobWorld();
		long seen[MERC_JOB_COUNT] = {};
		long rain = 0;
		MercState state;
		for (state.contractsDone = 0; state.contractsDone < 200; state.contractsDone++) {
			const MercContract c = mercRollContract(state, w, 0);
			REQUIRE(c.job >= 0);
			REQUIRE(c.job < MERC_JOB_COUNT);
			seen[c.job]++;
			rain += c.rain ? 1 : 0;
			CHECK(mercRollContract(state, w, 0).job == c.job);
			CHECK(mercRollContract(state, w, 0).rain == c.rain);
		}
		for (int job = 0; job < MERC_JOB_COUNT; job++)
			CHECK(seen[job] >= 20);
		CHECK(rain >= 20);
		CHECK(rain <= 80);
		CHECK(std::string(mercJobName(MERC_JOB_SWEEP)) == "sweep");
		CHECK(std::string(mercJobName(MERC_JOB_COUNT)).empty());

		// a licence fight is a fight, in any weather the map has
		state.contractsDone = 0;
		const MercContract champion = mercRollContract(state, w, 2);
		REQUIRE(champion.champion);
		CHECK(champion.job == MERC_JOB_ASSAULT);
		CHECK_FALSE(champion.rain);
	}

	TEST_CASE("a demolition target parses only when it is whole")
	{
		MercTarget t;
		REQUIRE(mercParseTarget("-1130.5, 704,166,123,-1,Ammo Dump", t));
		CHECK(t.x == doctest::Approx(-1130.5f));
		CHECK(t.y == doctest::Approx(704.0f));
		CHECK(t.row == 166);
		CHECK(t.col == 123);
		CHECK(t.team == -1);
		CHECK(t.name == "Ammo Dump");
		CHECK_FALSE(mercParseTarget("", t));
		CHECK_FALSE(mercParseTarget("1,2,3,4,5", t));
		CHECK_FALSE(mercParseTarget("1,2,3,4,5,", t));
		CHECK_FALSE(mercParseTarget("1,2,3,4,Ammo Dump", t));
		CHECK_FALSE(mercParseTarget("1,2,x,4,5,Ammo Dump", t));
		CHECK_FALSE(mercParseTarget("1,2,3,4,5,Ammo,Dump", t));
	}

	TEST_CASE("a job the ground cannot hold is settled as an assault")
	{
		const MercWorld w = jobWorld();
		const MercStart start = jobStart();
		const std::vector<MercSpot> noSpots;
		const std::vector<MercTarget> noTargets;
		for (int job = MERC_JOB_BOUNTY; job < MERC_JOB_COUNT; job++) {
			const MercState state = stateRolling(static_cast<MercJob>(job));
			const MercContract rolled = mercRollContract(state, w, 0);
			// without a start pair nothing but an assault can be placed
			MercContract c = rolled;
			mercSettleJob(c, state, w, 0, nullptr, noSpots, noTargets);
			CHECK(c.job == MERC_JOB_ASSAULT);
			CHECK(c.title == rolled.title);
			CHECK(has(c.blurb, rolled.blurb));
			CHECK(has(c.blurb, "Forecast: heavy rain.") == rolled.rain);
		}

		MercStart bare = start;
		bare.hasNpc = false;
		MercState state = stateRolling(MERC_JOB_DEFEND);
		MercContract c = mercRollContract(state, w, 0);
		mercSettleJob(c, state, w, 0, &bare, noSpots, noTargets);
		CHECK(c.job == MERC_JOB_ASSAULT);
		MercWorld noGarrison = w;
		noGarrison.garrison.clear();
		c = mercRollContract(state, noGarrison, 0);
		mercSettleJob(c, state, noGarrison, 0, &start, noSpots, noTargets);
		CHECK(c.job == MERC_JOB_ASSAULT);

		// one spot, or spots on the start, are no sweep
		state = stateRolling(MERC_JOB_SWEEP);
		c = mercRollContract(state, w, 0);
		mercSettleJob(c, state, w, 0, &start, {spotAt(100.0f, 100.0f), spotAt(-200.0f, 0.0f), spotAt(2000.0f, 2000.0f)},
			noTargets);
		CHECK(c.job == MERC_JOB_ASSAULT);
		CHECK(c.waypoints.empty());

		// a building too far from the lance, on top of it, or by the player's start
		state = stateRolling(MERC_JOB_DEMOLITION);
		c = mercRollContract(state, w, 0);
		std::vector<MercTarget> targets(3);
		REQUIRE(mercParseTarget("6000,0,1,1,-1,Ammo Dump", targets[0]));
		REQUIRE(mercParseTarget("4100,0,1,1,-1,Ammo Dump", targets[1]));
		REQUIRE(mercParseTarget("500,0,1,1,-1,Ammo Dump", targets[2]));
		mercSettleJob(c, state, w, 0, &start, noSpots, targets);
		CHECK(c.job == MERC_JOB_ASSAULT);
		CHECK(c.target.name.empty());

		// and the licence fight stays what it is
		state = MercState();
		c = mercRollContract(state, w, 2);
		c.job = MERC_JOB_BOUNTY;
		const std::string title = c.title;
		mercSettleJob(c, state, w, 0, &start, noSpots, noTargets);
		CHECK(c.title == title);
		CHECK(c.mark.empty());
	}

	TEST_CASE("a bounty is on the lance's leader")
	{
		const MercWorld w = jobWorld();
		const MercStart start = jobStart();
		const MercState state = stateRolling(MERC_JOB_BOUNTY);
		MercContract c = mercRollContract(state, w, 0);
		mercSettleJob(c, state, w, 0, &start, {}, {});
		REQUIRE(c.job == MERC_JOB_BOUNTY);
		REQUIRE_FALSE(c.mark.empty());
		CHECK(c.title == "Bounty: " + c.mark);
		CHECK(has(c.blurb, c.mark));
		CHECK(has(c.blurb, "Client: Steiner."));
		MercContract again = mercRollContract(state, w, 0);
		mercSettleJob(again, state, w, 0, &start, {}, {});
		CHECK(again.mark == c.mark);

		c.garrison.clear();
		c.civilians.clear();
		c.lance = mercParseUnits("48:Raven,46:Wolfhound");
		const std::string fit = mercBuildContractFit(kSource, c, &start);
		REQUIRE_FALSE(fit.empty());
		const std::string job = block(fit, "Team0Objective0");
		CHECK(has(job, "st Title = \"Kill " + c.mark + "\""));
		CHECK(has(job, "ul NumConditions = 1"));
		CHECK(has(job, "ul NumFailureConditions = 0"));
		const std::string kill = block(fit, "Team0Objective0Condition0");
		CHECK(has(kill, "ul ConditionSpecies = 3"));
		CHECK(has(kill, "DestroySpecificEnemyUnit"));
		// the leader is the first enemy part, and stands where the condition looks
		const std::string leader = block(fit, "Part2");
		CHECK(has(leader, "f PositionX = 4000.000000"));
		CHECK(has(kill, "f PositionX = 4000.000000"));
		CHECK(has(kill, "f PositionY = 0.000000"));
		CHECK(has(block(fit, "Warrior2"), "st Profile = \"PMWVeteran\""));
		CHECK(has(block(fit, "Warrior3"), "st Profile = \"PMWGreen\""));
		// the escorts are a bonus, not the job
		CHECK(has(block(fit, "Team0Objectives"), "ul NumObjectives = 3"));
		const std::string bonus = block(fit, "Team0Objective1");
		CHECK(has(bonus, "ul Priority = 2"));
		CHECK(has(bonus, "ul ResourcePoints = " + std::to_string(c.pay / 4)));
		CHECK(has(bonus, "b DisplayMarker = FALSE"));
		CHECK(has(bonus, "b HiddenTrigger = FALSE"));
		CHECK(has(bonus, "ul NumActions = 0"));
		CHECK(has(block(fit, "Team0Objective1Condition0"), "DestroyAllEnemyUnits"));
		CHECK(block(fit, "Team0Objective1Action0").empty());

		// nobody to call escorts
		c.lance.resize(1);
		CHECK(has(block(mercBuildContractFit(kSource, c, &start), "Team0Objectives"), "ul NumObjectives = 2"));
	}

	TEST_CASE("a defence brings the raiders to the garrison")
	{
		const MercWorld w = jobWorld();
		const MercStart start = jobStart();
		const MercState state = stateRolling(MERC_JOB_DEFEND);
		MercContract c = mercRollContract(state, w, 0);
		mercSettleJob(c, state, w, 0, &start, {}, {});
		REQUIRE(c.job == MERC_JOB_DEFEND);
		// a garrison even when the roll had none
		CHECK(c.garrison.size() >= 2);
		CHECK(c.garrisonCommander == "Lieutenant Sandoval");
		CHECK(c.title == "Hold the line");
		CHECK(has(c.blurb, "Lieutenant Sandoval is dug in on Tarsus"));
		CHECK_FALSE(has(c.blurb, "link up"));

		c.garrison = mercParseUnits("v123:Vedette,45:Werewolf");
		c.civilians = mercParseUnits("v219:Ambulance");
		c.lance = mercParseUnits("48:Raven,46:Wolfhound");
		const std::string fit = mercBuildContractFit(kSource, c, &start);
		REQUIRE_FALSE(fit.empty());
		// parts: 1 the player, 2 and 3 the raiders, 4 and 5 the garrison, 6 the ambulance
		for (int raider = 2; raider <= 3; raider++) {
			const std::string id = std::to_string(raider);
			const std::string pilot = block(fit, "Warrior" + id);
			CHECK(has(pilot, "st Brain = \"merc_raider\""));
			CHECK(has(pilot, "l NumCells = 8"));
			// where to march, and when, after the stock cells: an integer cell is written
			// "l Value", which the engine reads (the stock "f Value" ends the reading)
			CHECK(has(block(fit, "Warrior" + id + "Cell3"), "l Cell = 30\nl MemType = 1\nf Value = 3000.000000"));
			CHECK(has(block(fit, "Warrior" + id + "Cell4"), "l Cell = 31\nl MemType = 1\nf Value = -900.000000"));
			CHECK(has(block(fit, "Warrior" + id + "Cell5"), "l Cell = 32\nl MemType = 1\nf Value = 80.000000"));
			CHECK(has(block(fit, "Warrior" + id + "Cell6"), "l Cell = 33\nl MemType = 1\nf Value = -1.000000"));
			CHECK(has(block(fit, "Warrior" + id + "Cell7"), "l Cell = 34\nl MemType = 1\nf Value = -1.000000"));
			CHECK(has(block(fit, "Warrior" + id + "Cell1"), "l Cell = 9\nl MemType = 0\nl Value = 0\n"));
			CHECK(has(block(fit, "Warrior" + id + "Cell2"), "l Cell = 28\nl MemType = 0\nl Value = 0\n"));
		}
		// the garrison fights from the start: there is nothing to link up with
		CHECK(has(block(fit, "Warrior4"), "st Brain = \"merc_enemy\""));
		CHECK(has(block(fit, "Warrior5"), "st Brain = \"merc_enemy\""));
		CHECK(has(block(fit, "Warrior6"), "st Brain = \"dredattack01\""));
		CHECK(has(block(fit, "Warrior4"), "l NumCells = 3"));
		CHECK(has(block(fit, "Team0Objectives"), "ul NumObjectives = 2"));
		const std::string job = block(fit, "Team0Objective0");
		CHECK(has(job, "ul NumConditions = 1"));
		CHECK(has(job, "ul NumFailureConditions = 2"));
		CHECK(has(job, "f MarkerX = 3000.000000"));
		CHECK(has(job, "f MarkerY = -900.000000"));
		CHECK(has(block(fit, "Team0Objective0Condition0"), "DestroyAllEnemyUnits"));
		// lost when both of the garrison are: each failure condition is one of its units
		for (int n = 0; n < 2; n++) {
			const std::string lost = block(fit, "Team0Objective0FailureCondition" + std::to_string(n));
			// not "destroy": that also counts a unit on the player's team, as captured
			CHECK(has(lost, "ul FailureConditionSpecies = 13"));
			CHECK(has(lost, "st FailureConditionSpeciesString = \"DeadOrFledSpecificEnemyUnit\""));
			const std::string part = block(fit, "Part" + std::to_string(4 + n));
			const size_t x = part.find("f PositionX = "), y = part.find("f PositionY = ");
			REQUIRE(x != std::string::npos);
			CHECK(has(lost, part.substr(x, part.find('\n', x) - x)));
			CHECK(has(lost, part.substr(y, part.find('\n', y) - y)));
		}
		CHECK(block(fit, "Team0Objective0FailureCondition2").empty());
	}

	TEST_CASE("a sweep visits the nearest spots in turn and draws the raiders out")
	{
		const MercWorld w = jobWorld();
		const MercStart start = jobStart();
		const MercState state = stateRolling(MERC_JOB_SWEEP);
		MercContract c = mercRollContract(state, w, 0);
		// one on the start, the others at 1000, 2000 and 5000 from it
		const std::vector<MercSpot> spots = {spotAt(5000.0f, 0.0f), spotAt(300.0f, 0.0f), spotAt(0.0f, 2000.0f),
			spotAt(0.0f, 1000.0f)};
		mercSettleJob(c, state, w, 0, &start, spots, {});
		REQUIRE(c.job == MERC_JOB_SWEEP);
		REQUIRE(c.waypoints.size() >= 2);
		REQUIRE(c.waypoints.size() <= 3);
		CHECK(c.waypoints[0].y == doctest::Approx(1000.0f));
		CHECK(c.waypoints[1].y == doctest::Approx(2000.0f));
		if (c.waypoints.size() == 3)
			CHECK(c.waypoints[2].x == doctest::Approx(5000.0f));
		CHECK(c.title == "Sweep the area");

		c.waypoints.resize(2);
		c.garrison = mercParseUnits("45:Werewolf");
		c.garrisonCommander = "Lieutenant Sandoval";
		c.civilians.clear();
		c.lance = mercParseUnits("48:Raven");
		const std::string fit = mercBuildContractFit(kSource, c, &start);
		REQUIRE_FALSE(fit.empty());
		// the job, the link-up (which the garrison's brain watches at index 1), then the nav points
		CHECK(has(block(fit, "Team0Objectives"), "ul NumObjectives = 5"));
		const std::string job = block(fit, "Team0Objective0");
		CHECK(has(job, "st Title = \"Destroy the raiders\""));
		CHECK(has(job, "b DisplayMarker = FALSE"));
		CHECK(has(block(fit, "Team0Objective1"), "Link up with Lieutenant Sandoval"));
		CHECK(has(block(fit, "Warrior3"), "st Brain = \"merc_garrison\""));
		const std::string alpha = block(fit, "Team0Objective2"), beta = block(fit, "Team0Objective3");
		CHECK(has(alpha, "st Title = \"Sweep Nav Alpha\""));
		CHECK(has(beta, "st Title = \"Sweep Nav Beta\""));
		for (const std::string& nav : {alpha, beta}) {
			CHECK(has(nav, "ul Priority = 1"));
			CHECK(has(nav, "b DisplayMarker = TRUE"));
			CHECK(has(nav, "b HiddenTrigger = FALSE"));
			CHECK(has(nav, "ul NumActions = 0"));
		}
		CHECK(has(alpha, "f MarkerY = 1000.000000"));
		CHECK(has(block(fit, "Team0Objective2Condition0"), "f TargetCenterY = 1000.000000"));
		CHECK(has(block(fit, "Team0Objective3Condition0"), "f TargetCenterY = 2000.000000"));
		// the raiders march on the first nav point once any of the two is reached
		const std::string pilot = block(fit, "Warrior2");
		CHECK(has(pilot, "st Brain = \"merc_raider\""));
		CHECK(has(block(fit, "Warrior2Cell3"), "l Cell = 30\nl MemType = 1\nf Value = 0.000000"));
		CHECK(has(block(fit, "Warrior2Cell4"), "l Cell = 31\nl MemType = 1\nf Value = 1000.000000"));
		CHECK(has(block(fit, "Warrior2Cell5"), "f Value = 300.000000"));
		CHECK(has(block(fit, "Warrior2Cell6"), "l Cell = 33\nl MemType = 1\nf Value = 2.000000"));
		CHECK(has(block(fit, "Warrior2Cell7"), "l Cell = 34\nl MemType = 1\nf Value = 3.000000"));

		// without a garrison the nav points move up
		c.garrison.clear();
		const std::string alone = mercBuildContractFit(kSource, c, &start);
		CHECK(has(block(alone, "Team0Objective1"), "st Title = \"Sweep Nav Alpha\""));
		CHECK(has(block(alone, "Warrior2Cell6"), "f Value = 1.000000"));
		CHECK(has(block(alone, "Warrior2Cell7"), "f Value = 2.000000"));
	}

	TEST_CASE("a demolition names the nearest building the lance guards")
	{
		const MercWorld w = jobWorld();
		const MercStart start = jobStart();
		const MercState state = stateRolling(MERC_JOB_DEMOLITION);
		MercContract c = mercRollContract(state, w, 0);
		std::vector<MercTarget> targets(3);
		REQUIRE(mercParseTarget("4000,1000,10,20,-1,Power Generator", targets[0]));
		REQUIRE(mercParseTarget("4000,-600,166,123,1,Ammo Dump", targets[1]));
		REQUIRE(mercParseTarget("4050,0,1,1,-1,Hangar", targets[2]));
		mercSettleJob(c, state, w, 0, &start, {}, targets);
		REQUIRE(c.job == MERC_JOB_DEMOLITION);
		CHECK(c.target.name == "Ammo Dump");
		CHECK(c.title == "Destroy the Ammo Dump");
		CHECK(has(c.blurb, "working out of the Ammo Dump they hold"));

		c.garrison.clear();
		c.civilians.clear();
		c.lance = mercParseUnits("48:Raven");
		const std::string fit = mercBuildContractFit(kSource, c, &start);
		REQUIRE_FALSE(fit.empty());
		const std::string job = block(fit, "Team0Objective0");
		CHECK(has(job, "st Title = \"Destroy the Ammo Dump\""));
		CHECK(has(job, "f MarkerX = 4000.000000"));
		CHECK(has(job, "f MarkerY = -600.000000"));
		const std::string blow = block(fit, "Team0Objective0Condition0");
		CHECK(has(blow, "ul ConditionSpecies = 4"));
		CHECK(has(blow, "DestroySpecificStructure"));
		CHECK(has(blow, "f PositionX = 4000.000000\nf PositionY = -600.000000\nul CellX = 166\nul CellY = 123\nul Commander = 1\n"));
		// its guards stay where they are, and are a bonus even when there is one
		CHECK(has(block(fit, "Warrior2"), "st Brain = \"merc_enemy\""));
		CHECK(has(block(fit, "Team0Objective1"), "Bonus: destroy the defenders"));
		// they stand apart from the building, so they have a marker of their own
		CHECK(has(block(fit, "Team0Objective1"), "b DisplayMarker = TRUE"));
		CHECK(has(block(fit, "Team0Objective1"), "f MarkerX = 4000.000000\nf MarkerY = 0.000000"));
		CHECK(has(block(fit, "Team0Objective1Condition0"), "DestroyAllEnemyUnits"));
	}

	TEST_CASE("rain is set as the stock missions set it, and only when rolled")
	{
		const std::string source = std::string(kSource).replace(std::string(kSource).find("[Script]"), 0,
			"[Weather]\nul MaxRainDrops = 0\nf StartingRainLevel = 0.000000\nl ChanceOfRain = 0\nf BaseLighteningChance = 0.000000\n\n");
		MercContract c = testContract();
		const std::string dry = block(mercBuildContractFit(source, c), "Weather");
		CHECK(has(dry, "ul MaxRainDrops = 0"));
		CHECK(has(dry, "l ChanceOfRain = 0"));
		c.rain = true;
		const std::string wet = block(mercBuildContractFit(source, c), "Weather");
		CHECK(has(wet, "ul MaxRainDrops = 500"));
		CHECK(has(wet, "f StartingRainLevel = 3.000000"));
		CHECK(has(wet, "l ChanceOfRain = 100"));
		CHECK(has(wet, "f BaseLighteningChance = 0.040000"));
	}

	TEST_CASE("a job with nothing to build it from is built as an assault")
	{
		const MercStart start = jobStart();
		for (int job = MERC_JOB_DEFEND; job < MERC_JOB_COUNT; job++) {
			MercContract c = testContract();
			c.job = static_cast<MercJob>(job);
			const std::string fit = mercBuildContractFit(kSource, c, &start);
			REQUIRE_FALSE(fit.empty());
			CHECK(has(block(fit, "Team0Objective0Condition0"), "DestroyAllEnemyUnits"));
			CHECK(has(block(fit, "Team0Objective0"), "ul NumFailureConditions = 0"));
			CHECK(has(block(fit, "Warrior2"), "st Brain = \"merc_enemy\""));
			CHECK(has(block(fit, "Team0Objective0"), "b DisplayMarker = TRUE"));
		}
		// and any job without a start pair
		MercContract c = testContract();
		c.job = MERC_JOB_BOUNTY;
		CHECK(has(block(mercBuildContractFit(kSource, c, &start), "Team0Objective0Condition0"), "DestroyAllEnemyUnits"));
		c.mark = "Red Anneke";
		CHECK(has(block(mercBuildContractFit(kSource, c), "Team0Objective0Condition0"), "DestroyAllEnemyUnits"));
	}

	TEST_CASE("every contract ends at the drop zone, once the job is done")
	{
		const MercStart start = jobStart();
		for (int job = MERC_JOB_ASSAULT; job < MERC_JOB_COUNT; job++) {
			MercContract c = testContract();
			c.job = static_cast<MercJob>(job);
			c.mark = "Red Anneke";
			c.garrison = mercParseUnits("45:Werewolf");
			c.waypoints = {spotAt(0.0f, 1000.0f), spotAt(0.0f, 2000.0f)};
			REQUIRE(mercParseTarget("4000,-600,166,123,1,Ammo Dump", c.target));
			const std::string fit = mercBuildContractFit(kSource, c, &start);
			REQUIRE_FALSE(fit.empty());
			// the last objective of the file
			const std::string count = block(fit, "Team0Objectives");
			const long last = atol(count.c_str() + count.find('=') + 1) - 1;
			REQUIRE(last >= 1);
			const std::string name = "Team0Objective" + std::to_string(last);
			const std::string home = block(fit, name);
			CHECK(has(home, "st Title = \"Return to the drop zone\""));
			// primary, and closed until every primary objective before it is done
			CHECK(has(home, "ul Priority = 1"));
			CHECK(has(home, "b AllPreviousPrimaryObjectivesMustBeComplete = TRUE"));
			CHECK(has(home, "b HiddenTrigger = FALSE"));
			CHECK(has(home, "b DisplayMarker = TRUE"));
			CHECK(has(home, "ul ResourcePoints = 0"));
			CHECK(has(home, "ul NumActions = 0"));
			// where the lance was dropped
			const std::string reach = block(fit, name + "Condition0");
			CHECK(has(reach, "MoveAnyUnitToArea"));
			CHECK(has(reach, "f TargetCenterX = 0.000000\nf TargetCenterY = 0.000000\nf TargetRadius = 400.000000"));
			// nothing else waits on the others
			for (long i = 1; i < last; i++)
				CHECK(has(block(fit, "Team0Objective" + std::to_string(i)), "b AllPreviousPrimaryObjectivesMustBeComplete = FALSE"));
		}
		// without a start pair it is where the stock mission started the player
		const std::string stock = mercBuildContractFit(kSource, testContract());
		CHECK(has(block(stock, "Team0Objective1Condition0"), "f TargetCenterX = 100.000000\nf TargetCenterY = 100.000000"));
	}

	TEST_CASE("a night map comes up less often than a day map")
	{
		MercWorld w = testWorld();
		w.nightMaps = {"mc2_05"};
		const MercWorld plain = testWorld();
		long night = 0, plainNight = 0, changed = 0;
		MercState state;
		for (state.contractsDone = 0; state.contractsDone < 300; state.contractsDone++) {
			const MercContract c = mercRollContract(state, w, 0);
			const MercContract before = mercRollContract(state, plain, 0);
			CHECK(std::find(w.maps.begin(), w.maps.end(), c.map) != w.maps.end());
			CHECK(c.fileName == "merc_c0_" + c.map);
			CHECK(mercRollContract(state, w, 0).map == c.map);
			night += c.map == "mc2_05" ? 1 : 0;
			plainNight += before.map == "mc2_05" ? 1 : 0;
			// only a night pick is ever changed, and the rest of the roll is as it was
			if (c.map != before.map) {
				changed++;
				CHECK(before.map == "mc2_05");
			}
			CHECK(c.pay == before.pay);
			CHECK(c.lance.size() == before.lance.size());
			CHECK(c.job == before.job);
		}
		CHECK(plainNight >= 70);
		CHECK(night >= 8);
		CHECK(night <= plainNight / 2);
		CHECK(changed == plainNight - night);

		// a world of night maps only still has work
		w.nightMaps = w.maps;
		state.contractsDone = 0;
		CHECK_FALSE(mercRollContract(state, w, 0).map.empty());
		// and the rival's fight follows the same rule
		w.nightMaps = {"mc2_05"};
		long rivalNight = 0;
		for (state.contractsDone = 0; state.contractsDone < 300; state.contractsDone++)
			rivalNight += mercRollRivalContract(state, {w}, testRival(), 1).map == "mc2_05" ? 1 : 0;
		CHECK(rivalNight <= 50);
	}
}
