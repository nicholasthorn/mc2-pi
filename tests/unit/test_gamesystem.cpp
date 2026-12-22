// tests/unit/test_gamesystem.cpp
//
// The gamesys.fit settings that a new mission and a restored one share
// (code/gamesystem.h).

#include "doctest.h"

#include "gamesystem.h"
#include "inifile.h"

#include <array>
#include <string>

namespace {

mc2::GameSystem settingsOf(const char* name)
{
	FitIniFile fit;
	const std::string path = std::string(MC2_TEST_FIXTURE_DIR) + "/" + name;
	REQUIRE(fit.open(path.c_str()) == NO_ERR);
	return mc2::readGameSystem(fit);
}

} // namespace

TEST_SUITE("GameSystem") {

TEST_CASE("a setting the file has is read") {
	const mc2::GameSystem s = settingsOf("gamesys_override.fit");
	CHECK(s.maxVisualRange == 900.0f);
	CHECK(s.maxTreeLOSCellBlock == 2);
	CHECK(s.maxExtractUnitDistance == 640.5f);
}

TEST_CASE("a setting the file leaves out gets its default, whatever was read before") {
	settingsOf("gamesys_override.fit");
	const mc2::GameSystem s = settingsOf("gamesys_missing.fit");
	CHECK(s.maxTreeLOSCellBlock == 5);
	CHECK(s.maxExtractUnitDistance == 1280.0f);
	CHECK(s.defaultAttackRange == 75.0f);
	CHECK(s.baseHeadShotElevation == 1.0f);
	CHECK(s.godMode == 0);
	CHECK(s.footPrints == 1);
	CHECK(s.cheatHitDamage == 5.0f);
	CHECK(s.mineLayThrottle == 50);
	CHECK(s.mineSweepThrottle == 50);
}

TEST_CASE("each block is read from its own place") {
	const mc2::GameSystem s = settingsOf("gamesys_blocks.fit");
	CHECK(s.weaponRange == std::array<float, 4>{60.0f, 120.0f, 180.0f, 0.0f});
	CHECK(s.visualRangeTable[0] == 7);
	CHECK(s.visualRangeTable[2] == 9);
	CHECK(s.visualRangeTable[3] == 0);
	CHECK(s.forestMoveCost == 40);
	CHECK(s.mineDamage == 1.5f);
	CHECK(s.mineLayThrottle == 30);
	CHECK(s.strikeTimeToImpact == 4.0f);
	CHECK(s.totalSmokeSpheres == 12);
	CHECK(s.maxFiresBurning == 3);
	CHECK(s.maxFireBurnTime == 20.0f);
}

}
