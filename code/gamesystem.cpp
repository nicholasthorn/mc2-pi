// code/gamesystem.cpp: see gamesystem.h

#include "gamesystem.h"

#include "inifile.h"

#include <algorithm>

namespace mc2 {

namespace {

long readId(FitIniFile& file, auto key, float& value) { return file.readIdFloat(key, value); }
long readId(FitIniFile& file, auto key, long& value) { return file.readIdLong(key, value); }
long readId(FitIniFile& file, auto key, unsigned long& value) { return file.readIdULong(key, value); }
long readId(FitIniFile& file, auto key, unsigned char& value) { return file.readIdUChar(key, value); }

// The FIT readers write 0 for a key that is not there: a setting the file
// leaves out keeps the default it has.
void read(FitIniFile& file, auto key, auto& value)
{
	auto found = value;
	if (readId(file, key, found) == NO_ERR)
		value = found;
}

} // namespace

GameSystem readGameSystem(FitIniFile& file)
{
	GameSystem s;

	if (file.seekBlock("General") == NO_ERR)
	{
		read(file, "MaxVisualRange", s.maxVisualRange);
		read(file, "FireVisualRange", s.fireVisualRange);
		read(file, "MaxTreeLOSBlock", s.maxTreeLOSCellBlock);
		file.readIdFloatArray("WeaponRange", s.weaponRange.data(), static_cast<unsigned long>(s.weaponRange.size()));
		read(file, "DefaultAttackRange", s.defaultAttackRange);
		read(file, "BaseSensorRange", s.baseSensorRange);
		file.readIdLongArray("VisualRangeTable", s.visualRangeTable.data(), static_cast<unsigned long>(s.visualRangeTable.size()));
		read(file, "VisualRangeByHeightDifference", s.visualRangeByHeightDifference);
		read(file, "BaseHeadShotElevation", s.baseHeadShotElevation);
		read(file, "ForestMoveCost", s.forestMoveCost);
		read(file, "MaxUnitExtractDistance", s.maxExtractUnitDistance);
		read(file, "GodMode", s.godMode);
		read(file, "FootPrints", s.footPrints);
		read(file, "BonusTonnageDivisor", s.tonnageDivisor);
		read(file, "BonusPointsPerTon", s.resourcesPerTonDivided);
		read(file, "CheatHitDamage", s.cheatHitDamage);
	}

	if (file.seekBlock("Mine") == NO_ERR)
	{
		read(file, "BaseDamage", s.mineDamage);
		read(file, "SplashDamage", s.mineSplashDamage);
		read(file, "SplashRange", s.mineSplashRange);
		read(file, "Explosion", s.mineExplosion);
		read(file, "MineLayThrottle", s.mineLayThrottle);
		read(file, "MineSweepThrottle", s.mineSweepThrottle);
		read(file, "MineWaitTime", s.mineWaitTime);
		read(file, "StrikeWaitTime", s.strikeWaitTime);
		read(file, "StrikeTimeToImpact", s.strikeTimeToImpact);
	}

	if (file.seekBlock("Smoke") == NO_ERR)
	{
		read(file, "MaxSmokeSpheres", s.totalSmokeSpheres);
		read(file, "TotalSmokeShapeSize", s.totalSmokeShapeSize);
	}

	if (file.seekBlock("Fire") == NO_ERR)
	{
		read(file, "MaxFiresBurning", s.maxFiresBurning);
		read(file, "MaxFireBurnTime", s.maxFireBurnTime);
	}
	return s;
}

bool visualRangeByHeightDifference = false;

long visualRangeRow(float lookerZ, float targetZ, float floorZ, float ceilingZ, bool byHeightDifference)
{
	// The arithmetic of the 2001 code, kept to the bit: a deterministic run
	// must pick the same row as before.
	// A point with no height of its own (under the floor) is on the floor, so
	// the difference is never more than the looker's own height.
	const float height = lookerZ - (byHeightDifference ? std::max(targetZ, floorZ) : floorZ);
	const float step = (ceilingZ - floorZ) * 0.00390625f;
	if (step <= 1e-4f)		// Stuff::SMALL: a flat map has one row
		return 0;
	return std::clamp(static_cast<long>(height / step), 0L, 255L);
}

} // namespace mc2
