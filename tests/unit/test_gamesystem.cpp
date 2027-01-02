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
	CHECK(s.visualRangeByHeightDifference == 1);
}

TEST_CASE("a setting the file leaves out gets its default, whatever was read before") {
	settingsOf("gamesys_override.fit");
	const mc2::GameSystem s = settingsOf("gamesys_missing.fit");
	CHECK(s.maxTreeLOSCellBlock == 5);
	CHECK(s.visualRangeByHeightDifference == 0);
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

TEST_CASE("sight row by height above the floor, as shipped") {
	// a map from 0 to 2560: 10 units a row
	CHECK(mc2::visualRangeRow(0.0f, 500.0f, 0.0f, 2560.0f, false) == 0);
	CHECK(mc2::visualRangeRow(105.0f, 0.0f, 0.0f, 2560.0f, false) == 10);
	CHECK(mc2::visualRangeRow(105.0f, 2000.0f, 0.0f, 2560.0f, false) == 10);
	CHECK(mc2::visualRangeRow(1100.0f, 0.0f, 1000.0f, 3560.0f, false) == 10);
	CHECK(mc2::visualRangeRow(-50.0f, 0.0f, 0.0f, 2560.0f, false) == 0);
	CHECK(mc2::visualRangeRow(9000.0f, 0.0f, 0.0f, 2560.0f, false) == 255);
}

TEST_CASE("sight row by height above the target") {
	// level ground and uphill are row 0, wherever on the map
	CHECK(mc2::visualRangeRow(2000.0f, 2000.0f, 0.0f, 2560.0f, true) == 0);
	CHECK(mc2::visualRangeRow(100.0f, 900.0f, 0.0f, 2560.0f, true) == 0);
	// looking down gains a row each step
	CHECK(mc2::visualRangeRow(2000.0f, 1895.0f, 0.0f, 2560.0f, true) == 10);
	CHECK(mc2::visualRangeRow(1300.0f, 1195.0f, 1000.0f, 3560.0f, true) == 10);
	CHECK(mc2::visualRangeRow(9000.0f, 0.0f, 0.0f, 2560.0f, true) == 255);
	// a point under the floor is on it: no more rows than the old rule gives
	CHECK(mc2::visualRangeRow(1300.0f, 0.0f, 1000.0f, 3560.0f, true) == 30);
}

TEST_CASE("a flat map has one sight row") {
	CHECK(mc2::visualRangeRow(50.0f, 0.0f, 100.0f, 100.0f, false) == 0);
	CHECK(mc2::visualRangeRow(50.0f, 0.0f, 100.0f, 100.0f, true) == 0);
}

}
