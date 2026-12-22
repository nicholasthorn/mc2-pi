// tests/unit/test_scriptstate.cpp
//
// The [ScriptState] block of an in-mission save (code/scriptstate.h): what is
// written comes back, and a save without it, or with rubbish in it, loads.
#include "doctest.h"

#include "scriptstate.h"

#include <inifile.h>

#include <cstdio>
#include <functional>

using mc2::save::ScriptState;

namespace {

ScriptState readBack(const std::function<void(FitIniFile&)>& write)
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
	const ScriptState state = mc2::save::readScriptState(in);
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
	state.timers = {{1, 12.3456793f}, {8, 0.0333333351f}};
	for (long i = 0; i < 12; ++i)		// Done1 is not Done10
		state.ordersDone.push_back({i, i % 3, 1u << i});
	state.ordersDone.push_back({40, 1, 0x80000001u});
	const ScriptState back = readBack([&state](FitIniFile& fit) { mc2::save::writeScriptState(fit, state); });
	CHECK(back.saved);
	CHECK(back.invulnerable);
	CHECK(back.salvageCraft == 1);
	CHECK(back.repairTruck == 0);
	CHECK(back.artilleryPiece == -1);
	CHECK(back.deployer == 1);
	CHECK(back.timers == state.timers);
	CHECK(back.ordersDone == state.ordersDone);
}

TEST_CASE("a save from before the block says so, with every default") {
	const ScriptState back = readBack([](FitIniFile&) {});
	CHECK_FALSE(back.saved);
	CHECK_FALSE(back.invulnerable);
	CHECK(back.salvageCraft == -1);
	CHECK(back.timers.empty());
	CHECK(back.ordersDone.empty());
}

TEST_CASE("what cannot be meant is left out") {
	const ScriptState back = readBack([](FitIniFile& fit) {
		fit.writeBlock("ScriptState");
		fit.writeIdLong("SalvageCraft", 7);
		fit.writeIdLong("Timers", 1000000);
		fit.writeIdString("Timer0", "2 nan");
		fit.writeIdString("Timer1", "-4 3");
		fit.writeIdString("Timer2", "3 4.5");
		fit.writeIdLong("OrdersDone", 3);
		fit.writeIdString("Done0", "nothing");
		fit.writeIdString("Done1", "-1 0 5");
		fit.writeIdString("Done2", "6 0 5");
	});
	CHECK(back.saved);
	CHECK(back.salvageCraft == -1);
	CHECK(back.repairTruck == -1);
	CHECK(back.timers == std::vector<ScriptState::Timer>{{3, 4.5f}});
	CHECK(back.ordersDone == std::vector<ScriptState::OrdersDone>{{6, 0, 5u}});
}

}
