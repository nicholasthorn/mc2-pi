// code/scriptstate.h -- what a mission's scripts have set and done that the
// save's fixed records do not hold.
//
// Mission::save adds it to the mission data as a [ScriptState] block of named
// fields, which a build from before it does not look for. A save without the
// block loads as it did then: the scripts give their orders again, and the
// settings are left as Mission::load finds or resets them.
#pragma once

#include <ablorders.h>

#include <optional>
#include <vector>

class FitIniFile;

namespace mc2::save {

struct ScriptState
{
	struct Timer
	{
		long number = 0;
		float left = 0.0f;	// in seconds; one that ran out is not listed
		bool operator==(const Timer&) const = default;
	};

	bool invulnerable = false;
	// -1 as the campaign says, else 0 or 1 (LogisticsData's overrides)
	long salvageCraft = -1;
	long repairTruck = -1;
	long artilleryPiece = -1;
	long deployer = -1;
	std::vector<Timer> timers;
	std::vector<ABLOrdersDone> ordersDone;
};

void writeScriptState(FitIniFile& fit, const ScriptState& state);

// None when the file has no such block. A value that is no such thing is left
// at its default, an entry of a list left out.
std::optional<ScriptState> readScriptState(FitIniFile& fit);

} // namespace mc2::save
