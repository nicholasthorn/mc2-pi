// code/gamesystem.cpp: see gamesystem.h

#include "gamesystem.h"

#include "inifile.h"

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

} // namespace mc2
