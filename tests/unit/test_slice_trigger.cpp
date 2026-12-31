// tests/unit/test_slice_trigger.cpp
//
// The areas a script watches (code/trigger.h, trigger.cpp), cut from their
// files: a save lost them, so a loaded mission waited for ever for a unit to
// enter one (remaster 90298b5a9).
#include "doctest.h"

#include "scriptstate.h"

#include <vector>

namespace
{

struct Mover;
using MoverPtr = Mover*;

#include "trigger_class.inc"
#include "trigger_areas.inc"

using Saved = std::vector<mc2::save::ScriptState::Trigger>;

} // namespace

TEST_CASE("trigger areas: saved ones come back under their own numbers")
{
	TriggerAreaManager before;
	const long first = before.add(30, 30, 60, 60, TRIGGER_AREA_TEAM, 0);
	const long second = before.add(90, 90, 120, 120, TRIGGER_AREA_MOVER, 517);
	const long third = before.add(-300, 0, 90000, 12, TRIGGER_AREA_GROUP, 4);	// a script's numbers are unchecked
	before.triggerAreas[second].hit = true;
	before.remove(first);

	TriggerAreaManager after;
	after.add(0, 0, 9, 9, TRIGGER_AREA_TEAM, 1);	// not in the save: goes
	after.restore(before.areas());
	CHECK(after.areas() == before.areas());
	CHECK(after.areas().size() == 2);
	CHECK(after.isHit(second));
	CHECK_FALSE(after.isHit(third));
	CHECK(after.map[31][32] == second);
	CHECK(after.map[31][32] == before.map[31][32]);
	CHECK(after.add(1, 1, 2, 2, TRIGGER_AREA_TEAM, 0) == first);	// the freed number is free
	after.reset(second);
	CHECK_FALSE(after.isHit(second));
}

TEST_CASE("trigger areas: an entry outside the table is left out")
{
	TriggerAreaManager areas;
	areas.restore(Saved{
		{0, TRIGGER_AREA_TEAM, 0, {0, 0, 9, 9}, true},
		{MAX_TRIGGER_AREAS, TRIGGER_AREA_TEAM, 0, {0, 0, 9, 9}, true},
		{-1, TRIGGER_AREA_TEAM, 0, {0, 0, 9, 9}, true},
		{2, TRIGGER_AREA_NONE, 0, {0, 0, 9, 9}, true},
		{3, NUM_TRIGGER_AREA_TYPES, 0, {0, 0, 9, 9}, true},
		{4, TRIGGER_AREA_COMMANDER, 1, {0, 0, 9, 9}, true},
	});
	REQUIRE(areas.areas().size() == 1);
	CHECK(areas.isHit(4));
}
