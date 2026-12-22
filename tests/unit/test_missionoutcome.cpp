// tests/unit/test_missionoutcome.cpp: what a mission teaches a pilot
// (code/missionoutcome.h). Reading the rest of an outcome needs a mission.

#include "doctest.h"

#include "missionoutcome.h"

using mc2::PilotSkills;
using mc2::skillsAfterMission;

TEST_SUITE("MissionOutcome")
{

TEST_CASE("a pilot learns piloting just by coming along")
{
	const PilotSkills after = skillsAfterMission({ 40.0f, 35.0f }, {});
	CHECK(after.gunnery == 40.0f);
	CHECK(after.piloting == 36.0f);
}

TEST_CASE("a gunnery point is worth a hundredth, a piloting point all of it")
{
	const PilotSkills after = skillsAfterMission({ 40.0f, 35.0f }, { 250.0f, 2.0f });
	CHECK(after.gunnery == doctest::Approx(42.5f));
	CHECK(after.piloting == 38.0f);
}

TEST_CASE("no skill passes 80")
{
	const PilotSkills after = skillsAfterMission({ 79.5f, 79.5f }, { 1000.0f, 5.0f });
	CHECK(after.gunnery == 80.0f);
	CHECK(after.piloting == 80.0f);
}

} // TEST_SUITE("MissionOutcome")
