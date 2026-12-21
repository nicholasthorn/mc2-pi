// tests/unit/test_stall_watch.cpp
//
// stall_watch: when the watchdog says the main thread has stalled, and when
// the stall is over (planning/future-features/STALL-DUMP.md).

#include "doctest.h"

#include "utils/stall_watch.h"

using stall_watch::Event;
using stall_watch::Watch;

TEST_SUITE("StallWatch")
{
TEST_CASE("a beat that keeps moving is never a stall")
{
	Watch watch(20.0);
	for (int second = 0; second < 100; ++second)
		CHECK(watch.check(static_cast<uint64_t>(second), second, false) == Event::none);
}

TEST_CASE("a stall is reported once, when it reaches the limit, and its end once")
{
	Watch watch(20.0);
	CHECK(watch.check(5, 0.0, false) == Event::none);
	CHECK(watch.check(5, 19.9, false) == Event::none);
	CHECK(watch.check(5, 20.0, false) == Event::stalled);
	CHECK(watch.check(5, 21.0, false) == Event::none);
	CHECK(watch.check(5, 90.0, false) == Event::none);
	CHECK(watch.check(6, 94.5, false) == Event::over);
	CHECK(watch.stalledSeconds() == 94);
	CHECK(watch.check(7, 95.0, false) == Event::none);
	// and the next one is reported again
	CHECK(watch.check(7, 115.0, false) == Event::stalled);
}

TEST_CASE("time in the background does not count")
{
	Watch watch(20.0);
	CHECK(watch.check(1, 0.0, false) == Event::none);
	CHECK(watch.check(1, 10.0, true) == Event::none);
	CHECK(watch.check(1, 500.0, true) == Event::none);
	// back: the count starts again from here
	CHECK(watch.check(1, 510.0, false) == Event::none);
	CHECK(watch.check(1, 519.0, false) == Event::none);
	CHECK(watch.check(1, 520.0, false) == Event::stalled);
}

TEST_CASE("a limit of zero or less never reports")
{
	Watch watch(0.0);
	CHECK(watch.check(1, 0.0, false) == Event::none);
	CHECK(watch.check(1, 1e6, false) == Event::none);
	CHECK_FALSE(watch.on());
}

TEST_CASE("the limit from MC2_STALL_SECONDS")
{
	CHECK(stall_watch::limitFrom("") == 20.0);
	CHECK(stall_watch::limitFrom("0") == 0.0);
	CHECK(stall_watch::limitFrom("5") == 5.0);
	CHECK(stall_watch::limitFrom("2.5") == 2.5);
	// not a number: the default; out of range: the nearest that makes sense
	CHECK(stall_watch::limitFrom("soon") == 20.0);
	CHECK(stall_watch::limitFrom("-3") == 0.0);
	CHECK(stall_watch::limitFrom("99999") == 3600.0);
}
}
