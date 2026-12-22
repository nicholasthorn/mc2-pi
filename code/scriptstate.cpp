// code/scriptstate.cpp: see scriptstate.h

#include "scriptstate.h"

#include <inifile.h>
#include <mc2format.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace mc2::save {

namespace {

constexpr long kMostEntries = 4096;		// a damaged count is no reason to read on

long readCount(FitIniFile& fit, auto name)
{
	long value = 0;
	return fit.readIdLong(name, value) == NO_ERR ? std::clamp(value, 0L, kMostEntries) : 0;
}

long readOverride(FitIniFile& fit, auto name)
{
	long value = -1;
	return fit.readIdLong(name, value) == NO_ERR && (value == 0 || value == 1) ? value : -1;
}

} // namespace

void writeScriptState(FitIniFile& fit, const ScriptState& state)
{
	fit.writeBlock("ScriptState");
	fit.writeIdBoolean("Invulnerable", state.invulnerable);
	fit.writeIdLong("SalvageCraft", state.salvageCraft);
	fit.writeIdLong("RepairTruck", state.repairTruck);
	fit.writeIdLong("ArtilleryPiece", state.artilleryPiece);
	fit.writeIdLong("Deployer", state.deployer);

	// a list is its length, and then a line each: numbers in a string
	fit.writeIdLong("Timers", static_cast<long>(state.timers.size()));
	for (size_t i = 0; i < state.timers.size(); ++i)
		fit.writeIdString(mc2::fmt::format("Timer{}", i).c_str(),
			mc2::fmt::format("{} {:.9g}", state.timers[i].number, state.timers[i].left).c_str());
	fit.writeIdLong("OrdersDone", static_cast<long>(state.ordersDone.size()));
	for (size_t i = 0; i < state.ordersDone.size(); ++i)
	{
		const ScriptState::OrdersDone& done = state.ordersDone[i];
		fit.writeIdString(mc2::fmt::format("Done{}", i).c_str(),
			mc2::fmt::format("{} {} {}", done.script, done.word, done.flags).c_str());
	}
}

ScriptState readScriptState(FitIniFile& fit)
{
	ScriptState state;
	if (fit.seekBlock("ScriptState") != NO_ERR)
		return state;
	state.saved = true;
	if (fit.readIdBoolean("Invulnerable", state.invulnerable) != NO_ERR)
		state.invulnerable = false;
	state.salvageCraft = readOverride(fit, "SalvageCraft");
	state.repairTruck = readOverride(fit, "RepairTruck");
	state.artilleryPiece = readOverride(fit, "ArtilleryPiece");
	state.deployer = readOverride(fit, "Deployer");

	char text[128];
	const long timers = readCount(fit, "Timers");
	for (long i = 0; i < timers; ++i)
	{
		ScriptState::Timer timer;
		if (fit.readIdString(mc2::fmt::format("Timer{}", i).c_str(), text, sizeof(text) - 1) != NO_ERR)
			break;
		if (sscanf(text, "%ld %f", &timer.number, &timer.left) == 2 && timer.number >= 0 && std::isfinite(timer.left))
			state.timers.push_back(timer);
	}
	const long done = readCount(fit, "OrdersDone");
	for (long i = 0; i < done; ++i)
	{
		ScriptState::OrdersDone orders;
		if (fit.readIdString(mc2::fmt::format("Done{}", i).c_str(), text, sizeof(text) - 1) != NO_ERR)
			break;
		if (sscanf(text, "%ld %ld %u", &orders.script, &orders.word, &orders.flags) == 3 && orders.script >= 0 && orders.word >= 0)
			state.ordersDone.push_back(orders);
	}
	return state;
}

} // namespace mc2::save
