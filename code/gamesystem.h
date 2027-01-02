// code/gamesystem.h -- the settings of gamesys.fit that a mission's start and
// a restored save share.
#pragma once

#include <array>

class FitIniFile;

namespace mc2 {

// The [General], [Mine], [Smoke] and [Fire] settings, with the values a file
// that leaves one out gets. Every reading starts from these, so no value is
// left from the mission before.
struct GameSystem
{
	// [General]
	float maxVisualRange = 0.0f;
	float fireVisualRange = 0.0f;
	unsigned long maxTreeLOSCellBlock = 5;		// how far into trees a unit sees
	std::array<float, 4> weaponRange{};			// NUM_FIRERANGES
	float defaultAttackRange = 75.0f;
	float baseSensorRange = 0.0f;
	std::array<long, 256> visualRangeTable{};
	// 0: a looker's row of VisualRangeTable is its height above the map's
	// floor (as shipped). 1: its height above what it looks at, so row 0 is the
	// range on level ground or uphill, and the rows after it the gain from
	// looking down.
	unsigned char visualRangeByHeightDifference = 0;
	float baseHeadShotElevation = 1.0f;
	long forestMoveCost = 0;
	float maxExtractUnitDistance = 1280.0f;		// ten tiles
	unsigned char godMode = 0;
	unsigned char footPrints = 1;
	long tonnageDivisor = 1;
	long resourcesPerTonDivided = 0;
	float cheatHitDamage = 5.0f;

	// [Mine]
	float mineDamage = 0.0f;
	float mineSplashDamage = 0.0f;
	float mineSplashRange = 0.0f;
	long mineExplosion = -1;
	long mineLayThrottle = 50;
	long mineSweepThrottle = 50;
	float mineWaitTime = 0.0f;
	float strikeWaitTime = 0.0f;
	float strikeTimeToImpact = 0.0f;

	// [Smoke]
	long totalSmokeSpheres = 0;
	long totalSmokeShapeSize = 0;

	// [Fire]
	long maxFiresBurning = 0;
	float maxFireBurnTime = 0.0f;
};

// Reads them from the open gamesys.fit.
GameSystem readGameSystem(FitIniFile& file);

// The setting of the mission being played (loadGameSystem sets it).
extern bool visualRangeByHeightDifference;

// The row of VisualRangeTable for a looker at height lookerZ and something
// at targetZ, on a map whose heights run from floorZ to ceilingZ in 256
// steps. By height difference, the steps are counted from the target up to
// the looker (a target under the floor counts as on it); otherwise from the
// floor up to the looker.
long visualRangeRow(float lookerZ, float targetZ, float floorZ, float ceilingZ, bool byHeightDifference);

} // namespace mc2

// Opens gamesys.fit and reads all of it: a new mission and a restored one both
// start with this, and keep what it returns (Mission::gameSystem). Most readers
// still use the game's globals, which it sets too (mission.cpp).
mc2::GameSystem loadGameSystem();
