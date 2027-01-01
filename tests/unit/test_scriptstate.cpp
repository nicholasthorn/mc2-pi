// tests/unit/test_scriptstate.cpp
//
// The [ScriptState] block of an in-mission save (code/scriptstate.h): what is
// written comes back, and a save without it, or with rubbish in it, loads.
#include "doctest.h"

#include "scriptstate.h"

#include <inifile.h>

#include <cstdio>
#include <functional>
#include <optional>

using mc2::save::ScriptState;

namespace {

std::optional<ScriptState> readBack(const std::function<void(FitIniFile&)>& write)
{
	const char* path = "scriptstate_scratch.fit";
	{
		FitIniFile out;
		REQUIRE(out.create(path) == NO_ERR);
		out.writeBlock("Script");
		out.writeIdString("ScenarioScript", "mc2_01");
		write(out);
		out.close();
	}
	FitIniFile in;
	REQUIRE(in.open(path) == NO_ERR);
	const std::optional<ScriptState> state = mc2::save::readScriptState(in);
	in.close();
	std::remove(path);
	return state;
}

} // namespace

TEST_SUITE("ScriptState") {

TEST_CASE("what is written comes back") {
	ScriptState state;
	state.invulnerable = true;
	state.salvageCraft = 1;
	state.repairTruck = 0;
	state.deployer = 1;
	state.generalAlarm = true;
	state.values = {{0, 1.0f}, {49, -2.5f}};
	state.salvaged = {4, 117};
	state.timers = {{1, 12.3456793f}, {8, 0.0333333351f}};
	for (long i = 0; i < 12; ++i)		// Done1 is not Done10
		state.ordersDone.push_back({i, i % 3, 1u << i});
	state.ordersDone.push_back({40, 1, 0x80000001u});
	state.triggers = {{1, 2, 0, {30, 40, 60, 80}, true}, {15, 1, 517, {-3, 0, 900, 12}, false}};
	const std::optional<ScriptState> back = readBack([&state](FitIniFile& fit) { mc2::save::writeScriptState(fit, state); });
	REQUIRE(back);
	CHECK(back->invulnerable);
	CHECK(back->salvageCraft == 1);
	CHECK(back->repairTruck == 0);
	CHECK(back->artilleryPiece == -1);
	CHECK(back->deployer == 1);
	CHECK(back->generalAlarm == std::optional(true));
	CHECK(back->values == state.values);
	CHECK(back->salvaged == state.salvaged);
	CHECK(back->timers == state.timers);
	CHECK(back->triggers == state.triggers);
	CHECK(back->ordersDone == state.ordersDone);
}

TEST_CASE("a save from before the block has none") {
	CHECK_FALSE(readBack([](FitIniFile&) {}));
}

TEST_CASE("what cannot be meant is left out") {
	const std::optional<ScriptState> back = readBack([](FitIniFile& fit) {
		fit.writeBlock("ScriptState");
		fit.writeIdLong("SalvageCraft", 7);
		fit.writeIdString("Value0", "3 inf");
		fit.writeIdString("Value1", "-1 2");
		fit.writeIdString("Value2", "7 2");
		fit.writeIdString("Timer0", "2 nan");
		fit.writeIdString("Timer1", "-4 3");
		fit.writeIdString("Timer2", "3 4.5");
		fit.writeIdString("Trigger0", "1 2 0 30 40");
		fit.writeIdString("Trigger1", "4 2 0 30 40 60 80 1");
		fit.writeIdString("Done0", "nothing");
		fit.writeIdString("Done1", "-1 0 5");
		fit.writeIdString("Done2", "6 0 5");
	});
	REQUIRE(back);
	CHECK(back->salvageCraft == -1);
	CHECK(back->repairTruck == -1);
	CHECK_FALSE(back->generalAlarm);		// a save from before it had one
	CHECK(back->values == std::vector<ScriptState::Value>{{7, 2.0f}});
	CHECK(back->timers == std::vector<ScriptState::Timer>{{3, 4.5f}});
	CHECK(back->triggers == std::vector<ScriptState::Trigger>{{4, 2, 0, {30, 40, 60, 80}, true}});
	CHECK(back->ordersDone == std::vector<ABLOrdersDone>{{6, 0, 5u}});
}

}
