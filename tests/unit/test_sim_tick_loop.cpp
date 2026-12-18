// The tick loop's rules (code/sim_tick_loop.h, planning/future-features/SIM-TICK.md "Checks").
#include "doctest.h"
#include "../../code/sim_tick_loop.h"

#include <string>

using mc2::sim::TickClock;
using mc2::sim::runTicks;
using mc2::sim::kTickSeconds;

namespace {

// Records what the loop asked for, as a string: F frame part, S sim part,
// W wait for the worker, P start the worker.
struct FakeHost {
	std::string log;
	int busyChecks = 0;		// workerBusy() answers true this many times
	int stopOnSim = -1;		// the pass of this tick (0-based) ends the update
	double secondsPerTick = 0.0;	// wall time each sim part takes
	int sims = 0;
	double elapsed = 0.0;

	bool pass(bool runFrame, bool runSim)
	{
		if (runFrame)
			log += 'F';
		if (runSim) {
			log += 'S';
			elapsed += secondsPerTick;
			return sims++ == stopOnSim;
		}
		return false;
	}
	bool workerBusy() { return busyChecks > 0 && busyChecks--; }
	void finishWorker() { log += 'W'; }
	void startWorker() { log += 'P'; }
	double elapsedSeconds() const { return elapsed; }
};

}

TEST_CASE("tick loop: three ticks due run the frame part once and the sim part three times") {
	TickClock clock;
	FakeHost host;
	const auto run = runTicks(clock, 3, false, host);
	CHECK(run.ticks == 3);
	CHECK_FALSE(run.stopped);
	// every tick starts with the worker done; it gets the paths between ticks
	CHECK(host.log == "WFSPWSPWS");
}

TEST_CASE("tick loop: no tick due runs the frame part alone") {
	TickClock clock;
	FakeHost host;
	const auto run = runTicks(clock, 0, false, host);
	CHECK(run.ticks == 0);
	CHECK(host.log == "F");
}

TEST_CASE("tick loop: a busy worker defers the rest without a fixed step") {
	TickClock clock;
	FakeHost host;
	host.busyChecks = 1;
	const auto run = runTicks(clock, 3, false, host);
	CHECK(run.ticks == 1);
	CHECK(host.log == "WFSP");
	// the two ticks not run are banked: the next update runs them
	CHECK(clock.alpha() == 1.0);
	CHECK(clock.advance(kTickSeconds / 2, 1.0) == 2);
}

TEST_CASE("tick loop: a busy worker is waited for under a fixed step") {
	TickClock clock;
	FakeHost host;
	host.busyChecks = 5;
	const auto run = runTicks(clock, 3, true, host);
	CHECK(run.ticks == 3);
	CHECK(host.log == "WFSPWSPWS");
	CHECK(clock.alpha() == 0.0);
}

TEST_CASE("tick loop: a spent catch-up budget defers, except under a fixed step") {
	TickClock clock;
	FakeHost host;
	host.secondsPerTick = 0.005;	// the second tick takes the update past 8 ms
	CHECK(runTicks(clock, 3, false, host).ticks == 2);
	CHECK(host.log == "WFSPWSP");
	CHECK(clock.advance(kTickSeconds / 2, 1.0) == 1);

	TickClock fixedClock;
	FakeHost fixedHost;
	fixedHost.secondsPerTick = 0.005;
	CHECK(runTicks(fixedClock, 3, true, fixedHost).ticks == 3);
}

TEST_CASE("tick loop: a pass that ends the mission stops the update") {
	TickClock clock;
	FakeHost host;
	host.stopOnSim = 1;
	const auto run = runTicks(clock, 3, true, host);
	CHECK(run.ticks == 2);
	CHECK(run.stopped);
	CHECK(host.log == "WFSPWS");

	FakeHost frameOnly;
	frameOnly.stopOnSim = 0;
	CHECK_FALSE(runTicks(clock, 0, false, frameOnly).stopped);
}
