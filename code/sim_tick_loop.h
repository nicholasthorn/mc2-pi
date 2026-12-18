#pragma once
// One mission update on the fixed tick (planning/future-features/SIM-TICK.md,
// step 1). Pure: Mission::update supplies the passes, the path worker and the
// wall clock through a host, so the rules below are unit tested
// (tests/unit/test_sim_tick_loop.cpp).
//
// The update has a frame part (input, interface, camera, terrain geometry),
// which runs once per update at the frame's own length, and a sim part
// (clock, timers, paths, objects, scripts, end of mission), which runs once per
// tick at the tick's length. The first tick of an update runs both; further
// ticks the sim part alone; an update with no tick due the frame part alone.

#include "sim_tick_clock.h"

namespace mc2::sim {

// What one update ran.
struct TickRun {
	int ticks = 0;			// sim parts run
	bool stopped = false;	// a pass ended the update (the mission is over)
};

// Runs `due` ticks (from TickClock::advance). The host has:
//   bool pass(bool runFrame, bool runSim)  one pass of the update; true stops it
//   bool workerBusy()                       the path worker is still on the last tick's paths
//   void finishWorker()                     wait for the worker (every tick starts with it)
//   void startWorker()                      hand the worker this tick's paths, between ticks
//   double elapsedSeconds()                 wall time since the update began
// Without a fixed step, a busy worker or a spent catch-up budget hands the
// rest of the ticks back to the clock (defer), so the frame draws and they run
// next update. With a fixed step the next tick waits for the worker and the
// budget does not count, so every run of a mission plays out the same.
template <class Host>
TickRun runTicks(TickClock& clock, int due, bool fixedStep, Host& host)
{
	TickRun run;
	if (due <= 0) {
		run.stopped = host.pass(true, false);
		return run;
	}
	for (int tick = 0; tick < due; ++tick) {
		if (tick > 0 && !fixedStep && (host.workerBusy() || catchUpSpent(host.elapsedSeconds()))) {
			clock.defer(due - tick);
			break;
		}
		host.finishWorker();
		run.stopped = host.pass(tick == 0, true);
		++run.ticks;
		if (run.stopped)
			break;
		if (tick + 1 < due)
			host.startWorker();
	}
	return run;
}

}  // namespace mc2::sim
