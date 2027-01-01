// code/scriptstate.cpp: see scriptstate.h

#include "scriptstate.h"

#include <inifile.h>
#include <mc2format.h>

#include <cmath>
#include <cstdio>

namespace mc2::save {

namespace {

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

	if (state.generalAlarm)
		fit.writeIdBoolean("GeneralAlarm", *state.generalAlarm);

	// a list is a line for each, numbered from 0: numbers in a string
	for (size_t i = 0; i < state.values.size(); ++i)
		fit.writeIdString(mc2::fmt::format("Value{}", i).c_str(),
			mc2::fmt::format("{} {:.9g}", state.values[i].number, state.values[i].value).c_str());
	for (size_t i = 0; i < state.salvaged.size(); ++i)
		fit.writeIdLong(mc2::fmt::format("Salvaged{}", i).c_str(), state.salvaged[i]);
	for (size_t i = 0; i < state.timers.size(); ++i)
		fit.writeIdString(mc2::fmt::format("Timer{}", i).c_str(),
			mc2::fmt::format("{} {:.9g}", state.timers[i].number, state.timers[i].left).c_str());
	for (size_t i = 0; i < state.triggers.size(); ++i)
	{
		const ScriptState::Trigger& t = state.triggers[i];
		fit.writeIdString(mc2::fmt::format("Trigger{}", i).c_str(),
			mc2::fmt::format("{} {} {} {} {} {} {} {}", t.area, t.type, t.param, t.dim[0], t.dim[1], t.dim[2], t.dim[3], t.hit ? 1 : 0).c_str());
	}
	for (size_t i = 0; i < state.ordersDone.size(); ++i)
	{
		const ABLOrdersDone& done = state.ordersDone[i];
		fit.writeIdString(mc2::fmt::format("Done{}", i).c_str(),
			mc2::fmt::format("{} {} {}", done.script, done.word, done.flags).c_str());
	}
}

std::optional<ScriptState> readScriptState(FitIniFile& fit)
{
	if (fit.seekBlock("ScriptState") != NO_ERR)
		return std::nullopt;
	ScriptState state;
	if (fit.readIdBoolean("Invulnerable", state.invulnerable) != NO_ERR)
		state.invulnerable = false;
	state.salvageCraft = readOverride(fit, "SalvageCraft");
	state.repairTruck = readOverride(fit, "RepairTruck");
	state.artilleryPiece = readOverride(fit, "ArtilleryPiece");
	state.deployer = readOverride(fit, "Deployer");

	if (bool alarm = false; fit.readIdBoolean("GeneralAlarm", alarm) == NO_ERR)
		state.generalAlarm = alarm;

	char text[128];
	for (long i = 0; fit.readIdString(mc2::fmt::format("Value{}", i).c_str(), text, sizeof(text) - 1) == NO_ERR; ++i)
	{
		ScriptState::Value value;
		if (sscanf(text, "%ld %f", &value.number, &value.value) == 2 && value.number >= 0 && std::isfinite(value.value))
			state.values.push_back(value);
	}
	long handle = 0;
	for (long i = 0; fit.readIdLong(mc2::fmt::format("Salvaged{}", i).c_str(), handle) == NO_ERR; ++i)
		state.salvaged.push_back(handle);
	for (long i = 0; fit.readIdString(mc2::fmt::format("Timer{}", i).c_str(), text, sizeof(text) - 1) == NO_ERR; ++i)
	{
		ScriptState::Timer timer;
		if (sscanf(text, "%ld %f", &timer.number, &timer.left) == 2 && timer.number >= 0 && std::isfinite(timer.left))
			state.timers.push_back(timer);
	}
	for (long i = 0; fit.readIdString(mc2::fmt::format("Trigger{}", i).c_str(), text, sizeof(text) - 1) == NO_ERR; ++i)
	{
		ScriptState::Trigger t;
		int hit = 0;
		if (sscanf(text, "%ld %ld %ld %ld %ld %ld %ld %d", &t.area, &t.type, &t.param,
				&t.dim[0], &t.dim[1], &t.dim[2], &t.dim[3], &hit) != 8)
			continue;
		t.hit = hit != 0;
		state.triggers.push_back(t);
	}
	for (long i = 0; fit.readIdString(mc2::fmt::format("Done{}", i).c_str(), text, sizeof(text) - 1) == NO_ERR; ++i)
	{
		ABLOrdersDone done;
		if (sscanf(text, "%ld %ld %u", &done.script, &done.word, &done.flags) == 3 && done.script >= 0 && done.word >= 0)
			state.ordersDone.push_back(done);
	}
	return state;
}

} // namespace mc2::save
