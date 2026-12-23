// tests/unit/test_loadout_list_lines.cpp
//
// A mech's loadout list named a fitted sensor or ECM twice
// (code/loadout_list_lines.h).
#include "doctest.h"

#include "loadout_list_lines.h"

using mc2::loadout_list::builtInLine;

TEST_SUITE("LoadoutListLines") {

TEST_CASE("a fitted sensor is not named again")
{
	CHECK(builtInLine(true, 15) == 0);
}

TEST_CASE("the chassis's own is named when none is fitted")
{
	CHECK(builtInLine(false, 38) == 38);
	CHECK(builtInLine(false, -1) == 0);
}

}
