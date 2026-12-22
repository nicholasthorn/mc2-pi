// code/gamesystem.cpp: see gamesystem.h

#include "gamesystem.h"

#include "inifile.h"

namespace mc2 {

namespace {

// The FIT readers write 0 for a key that is not there: a setting the file
// leaves out keeps the default it has.
template <typename Value>
void read(FitIniFile& file, long (FitIniFile::*reader)(const char*, Value&), const char* key, Value& value)
{
	Value found{};
	if ((file.*reader)(key, found) == NO_ERR)
		value = found;
}

} // namespace

GameSystem readGameSystem(FitIniFile& file)
{
	GameSystem s;
	const auto readFloat = [&](const char* key, float& value) { read(file, &FitIniFile::readIdFloat, key, value); };
	const auto readLong = [&](const char* key, long& value) { read(file, &FitIniFile::readIdLong, key, value); };
	const auto readUChar = [&](const char* key, unsigned char& value) { read(file, &FitIniFile::readIdUChar, key, value); };

	if (file.seekBlock("General") == NO_ERR)
	{
		readFloat("MaxVisualRange", s.maxVisualRange);
		readFloat("FireVisualRange", s.fireVisualRange);
		read<unsigned long>(file, &FitIniFile::readIdULong, "MaxTreeLOSBlock", s.maxTreeLOSCellBlock);
		file.readIdFloatArray("WeaponRange", s.weaponRange.data(), static_cast<unsigned long>(s.weaponRange.size()));
		readFloat("DefaultAttackRange", s.defaultAttackRange);
		readFloat("BaseSensorRange", s.baseSensorRange);
		file.readIdLongArray("VisualRangeTable", s.visualRangeTable.data(), static_cast<unsigned long>(s.visualRangeTable.size()));
		readFloat("BaseHeadShotElevation", s.baseHeadShotElevation);
		readLong("ForestMoveCost", s.forestMoveCost);
		readFloat("MaxUnitExtractDistance", s.maxExtractUnitDistance);
		readUChar("GodMode", s.godMode);
		readUChar("FootPrints", s.footPrints);
		readLong("BonusTonnageDivisor", s.tonnageDivisor);
		readLong("BonusPointsPerTon", s.resourcesPerTonDivided);
		readFloat("CheatHitDamage", s.cheatHitDamage);
	}

	if (file.seekBlock("Mine") == NO_ERR)
	{
		readFloat("BaseDamage", s.mineDamage);
		readFloat("SplashDamage", s.mineSplashDamage);
		readFloat("SplashRange", s.mineSplashRange);
		readLong("Explosion", s.mineExplosion);
		readLong("MineLayThrottle", s.mineLayThrottle);
		readLong("MineSweepThrottle", s.mineSweepThrottle);
		readFloat("MineWaitTime", s.mineWaitTime);
		readFloat("StrikeWaitTime", s.strikeWaitTime);
		readFloat("StrikeTimeToImpact", s.strikeTimeToImpact);
	}

	if (file.seekBlock("Smoke") == NO_ERR)
	{
		readLong("MaxSmokeSpheres", s.totalSmokeSpheres);
		readLong("TotalSmokeShapeSize", s.totalSmokeShapeSize);
	}

	if (file.seekBlock("Fire") == NO_ERR)
	{
		readLong("MaxFiresBurning", s.maxFiresBurning);
		readFloat("MaxFireBurnTime", s.maxFireBurnTime);
	}
	return s;
}

} // namespace mc2
