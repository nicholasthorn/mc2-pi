#ifndef LOAD_THREADS_H
#define LOAD_THREADS_H

// Threads that help while a mission loads (MC2_LOAD_THREADS,
// planning/future-features/MISSION-PRELOAD.md).

#include "Gates/gate.h"

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

namespace mc2 {

// How many suit this machine: one core is left to the load itself.
inline unsigned loadThreadsFor(unsigned cores)
{
	return std::clamp(cores, 1u, 5u) - 1;	// cores is 0 where the system will not say
}

inline unsigned loadThreads()
{
	const int asked = gate::get<"MC2_LOAD_THREADS">();
	return (asked < 0) ? loadThreadsFor(std::thread::hardware_concurrency()) : static_cast<unsigned>(std::min(asked, 16));
}

// Calls job(first, last) until 0 .. count-1 is done, a few pieces a thread, on
// this thread and helpers more; back when all of it is. The order is not
// fixed, so no piece may depend on another.
template <class Job> void parallelFor(unsigned helpers, int count, const Job& job)
{
	const int piece = std::max(1, count / (static_cast<int>(helpers + 1) * 8));
	std::atomic<int> next{ 0 };
	const auto work = [&] {
		for (int first = next.fetch_add(piece); first < count; first = next.fetch_add(piece))
			job(first, std::min(first + piece, count));
	};
	std::vector<std::thread> threads;
	if (count > piece) {
		threads.reserve(helpers);
		for (unsigned i = 0; i < helpers; i++)
			threads.emplace_back(work);
	}
	work();
	for (std::thread& thread : threads)
		thread.join();
}

} // namespace mc2

#endif
