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

	// An area that tells the scripts when a unit enters it (addtriggerarea):
	// they hold its number and ask by it, so it comes back under the same one.
	struct Trigger
	{
		long area = 0;
		long type = 0;		// TriggerAreaType
		long param = 0;		// the unit, team, group or commander it is for
		long dim[4] = {};	// cells: top row, left column, bottom row, right column
		bool hit = false;
		bool operator==(const Trigger&) const = default;
	};

	// A value of a script's setglobalvalue that is not 0.
	struct Value
	{
		long number = 0;
		float value = 0.0f;
		bool operator==(const Value&) const = default;
	};

	bool invulnerable = false;
	// -1 as the campaign says, else 0 or 1 (LogisticsData's overrides)
	long salvageCraft = -1;
	long repairTruck = -1;
	long artilleryPiece = -1;
	long deployer = -1;
	// None in a save from before it had this and the values: what the game has
	// of both is then left as it is.
	std::optional<bool> generalAlarm;
	std::vector<Value> values;
	std::vector<long> salvaged;	// handles of the units that changed sides
	std::vector<Timer> timers;
	std::vector<Trigger> triggers;
	std::vector<ABLOrdersDone> ordersDone;
};

void writeScriptState(FitIniFile& fit, const ScriptState& state);

// None when the file has no such block. A value that is no such thing is left
// at its default, an entry of a list left out.
std::optional<ScriptState> readScriptState(FitIniFile& fit);

} // namespace mc2::save
