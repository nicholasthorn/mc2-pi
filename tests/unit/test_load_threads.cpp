// tests/unit/test_load_threads.cpp: work shared out over threads is done once
// and all of it (mclib/load_threads.h).

#include "doctest.h"

#include "load_threads.h"

TEST_SUITE("LoadThreads")
{

TEST_CASE("one core is left to the load, and four threads are enough")
{
	CHECK(mc2::loadThreadsFor(0) == 0);
	CHECK(mc2::loadThreadsFor(1) == 0);
	CHECK(mc2::loadThreadsFor(4) == 3);
	CHECK(mc2::loadThreadsFor(6) == 4);
	CHECK(mc2::loadThreadsFor(32) == 4);
}

TEST_CASE("every index is visited once, whatever the threads")
{
	for (const unsigned helpers : { 0u, 1u, 4u })
		for (const int count : { 0, 1, 5, 1000 }) {
			CAPTURE(helpers);
			CAPTURE(count);
			std::vector<int> visits(static_cast<size_t>(count), 0);
			mc2::parallelFor(helpers, count, [&](int first, int last) {
				for (int i = first; i < last; i++)
					visits[static_cast<size_t>(i)]++;
			});
			CHECK(std::count(visits.begin(), visits.end(), 1) == count);
		}
}

}
