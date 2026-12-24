// tests/unit/test_load_timer.cpp: where a mission load's time is put
// (GameOS/gameos/utils/load_timer.h).

#include "doctest.h"

#include <utils/load_timer.h>

using load_timer::Recorder;
using load_timer::Work;

static const load_timer::Total& of(const load_timer::Stage& stage, Work work)
{
	return stage.work[static_cast<size_t>(work)];
}

TEST_SUITE("LoadTimer")
{

TEST_CASE("a load is cut into stages that add up")
{
	Recorder r;
	CHECK_FALSE(r.running());
	r.begin("one", 10.0);
	CHECK(r.running());
	r.stage("two", 13.0);
	r.end(14.0);
	CHECK_FALSE(r.running());
	REQUIRE(r.stages().size() == 2);
	CHECK(r.stages()[0].name == "one");
	CHECK(r.stages()[0].seconds == doctest::Approx(3.0));
	CHECK(r.stages()[1].seconds == doctest::Approx(1.0));
	CHECK(r.seconds() == doctest::Approx(4.0));

	r.begin("again", 20.0);
	CHECK(r.stages().size() == 1);
}

TEST_CASE("work inside other work counts once, for the inner one")
{
	Recorder r;
	r.begin("one", 0.0);
	r.enter(Work::Script, 1.0);
	r.enter(Work::Read, 2.0);
	r.leave(5.0, 100);
	r.leave(6.0, 0);
	r.end(7.0);
	const load_timer::Stage& stage = r.stages()[0];
	CHECK(of(stage, Work::Script).seconds == doctest::Approx(2.0));
	CHECK(of(stage, Work::Read).seconds == doctest::Approx(3.0));
	CHECK(of(stage, Work::Read).bytes == 100);
	CHECK(of(stage, Work::Read).calls == 1);
	CHECK(stage.seconds == doctest::Approx(7.0));
}

TEST_CASE("work across a stage's end is shared between the two")
{
	Recorder r;
	r.begin("one", 0.0);
	r.enter(Work::Upload, 1.0);
	r.stage("two", 3.0);
	r.leave(4.0, 0);
	r.end(4.0);
	CHECK(of(r.stages()[0], Work::Upload).seconds == doctest::Approx(2.0));
	CHECK(of(r.stages()[1], Work::Upload).seconds == doctest::Approx(1.0));
}

TEST_CASE("nothing is recorded outside a load, or for a leave with no enter")
{
	Recorder r;
	r.enter(Work::Read, 1.0);
	r.leave(2.0, 5);
	r.stage("lost", 3.0);
	r.end(4.0);
	CHECK(r.stages().empty());
	r.begin("one", 5.0);
	r.leave(6.0, 5);
	r.end(7.0);
	CHECK(of(r.stages()[0], Work::Read).calls == 0);
}

} // TEST_SUITE
