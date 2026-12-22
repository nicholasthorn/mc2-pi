// code/scriptstate.h -- what a mission's scripts have set and done that the
// save's fixed records do not hold.
//
// Mission::save adds it to the mission data as a [ScriptState] block of named
// fields, which a build from before it does not look for. A save without the
// block loads as it did then: the scripts give their orders again, and the
// settings are left as Mission::load finds or resets them.
#pragma once

#include <cstdint>
#include <vector>

class FitIniFile;

namespace mc2::save {

struct ScriptState
{
	// 32 of the orders a script's state has finished, so that it goes on from
	// the next (ABLModule::orderCallFlags). A word not listed is 0.
	struct OrdersDone
	{
		long script = 0;	// its place among the running scripts
		long word = 0;
		uint32_t flags = 0;
		bool operator==(const OrdersDone&) const = default;
	};
	struct Timer
	{
		long number = 0;
		float left = 0.0f;	// in seconds; one that ran out is not listed
		bool operator==(const Timer&) const = default;
	};

	bool saved = false;		// the save has the block
	bool invulnerable = false;
	// -1 as the campaign says, else 0 or 1 (LogisticsData's overrides)
	long salvageCraft = -1;
	long repairTruck = -1;
	long artilleryPiece = -1;
	long deployer = -1;
	std::vector<Timer> timers;
	std::vector<OrdersDone> ordersDone;
};

void writeScriptState(FitIniFile& fit, const ScriptState& state);

// `saved` is false when the file has none. A value that is no such thing is
// left at its default, an entry of a list left out.
ScriptState readScriptState(FitIniFile& fit);

} // namespace mc2::save
