// tests/unit/test_slice_mechclass.cpp
//
// The weight class limits BattleMech::loadGameSystem (code/mech.cpp) reads from
// gamesys.fit's [Mech:Class] block, compiled from a source slice against a
// stub file. The medium limit was read from "MaxHeavyMech" (75 t) instead of
// "MaxMediumMech" (55 t), so every 55 to 74 t mech was classed medium and no
// mech was heavy. The class sets the experience a kill earns and the kill
// statistics. Ported from the Vulkan remaster (2f7fa6e9a).

#include "doctest.h"

#include <map>
#include <string>

namespace
{

constexpr long NO_ERR = 0;
constexpr long BLOCK_NOT_FOUND = -1;
constexpr long ID_NOT_FOUND = -2;

// as in code/mechclass.h
enum MechClass { MECH_CLASS_NONE, MECH_CLASS_LIGHT, MECH_CLASS_MEDIUM, MECH_CLASS_HEAVY, MECH_CLASS_ASSAULT, NUM_MECH_CLASSES };

float MechClassWeights[NUM_MECH_CLASSES] = {0.0f, 35.0f, 55.0f, 75.0f, 100.0f};

// [block] -> name -> value
struct FitIniFile
{
	std::map<std::string, std::map<std::string, float>> blocks;
	std::string current;

	long seekBlock(const char* name)
	{
		if (!blocks.count(name))
			return BLOCK_NOT_FOUND;
		current = name;
		return NO_ERR;
	}
	long readIdFloat(const char* name, float& value)
	{
		auto& block = blocks[current];
		auto it = block.find(name);
		if (it == block.end())
			return ID_NOT_FOUND;
		value = it->second;
		return NO_ERR;
	}
};

// BattleMech::loadGameSystem's [Mech:Class] part
long loadMechClasses(FitIniFile* mechFile)
{
	long result = 0;
#include "mech_class_weights.inc"
	return result;
}

} // namespace

TEST_CASE("mech classes: each limit is read from its own key")
{
	FitIniFile file;
	file.blocks["Mech:Class"] = {{"MaxLightMech", 30.0f}, {"MaxMediumMech", 50.0f}, {"MaxHeavyMech", 70.0f}};
	CHECK(loadMechClasses(&file) == NO_ERR);
	CHECK(MechClassWeights[MECH_CLASS_LIGHT] == 30.0f);
	CHECK(MechClassWeights[MECH_CLASS_MEDIUM] == 50.0f);
	CHECK(MechClassWeights[MECH_CLASS_HEAVY] == 70.0f);
	CHECK(MechClassWeights[MECH_CLASS_ASSAULT] == 100.0f);
}

TEST_CASE("mech classes: a missing key is an error")
{
	FitIniFile file;
	file.blocks["Mech:Class"] = {{"MaxLightMech", 35.0f}, {"MaxHeavyMech", 75.0f}};
	CHECK(loadMechClasses(&file) != NO_ERR);
	FitIniFile none;
	CHECK(loadMechClasses(&none) == BLOCK_NOT_FOUND);
}
