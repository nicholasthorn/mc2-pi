// tests/unit/test_mover_sim_rules.cpp: code/mover_sim_rules.h
#include "doctest.h"

#include "mover_sim_rules.h"

using mc2::mover_sim::clampPivotTurn;

TEST_CASE("a pivot turns to the side it is asked to, a frame's worth at most")
{
	CHECK(clampPivotTurn(30.0f, 2.0f) == 2.0f);
	CHECK(clampPivotTurn(-30.0f, 2.0f) == -2.0f);	// this one came back as +2
	CHECK(clampPivotTurn(1.5f, 2.0f) == 1.5f);
	CHECK(clampPivotTurn(-1.5f, 2.0f) == -1.5f);
	CHECK(clampPivotTurn(-30.0f, 0.0f) == 0.0f);	// no time has passed
}
