// tests/unit/test_mover_health.cpp: code/mover_health.h
#include "doctest.h"

#include "mover_health.h"

#include <limits>

TEST_SUITE("MoverHealth") {

TEST_CASE("the armor ratio is what is left, and whole for a location that has none") {
	CHECK(mover_health::armorRatio(10.0f, 40.0f) == 0.25f);
	CHECK(mover_health::armorRatio(0.0f, 40.0f) == 0.0f);
	CHECK(mover_health::armorRatio(0.0f, 0.0f) == 1.0f);
}

TEST_CASE("wounds stay inside the table of 7") {
	CHECK(mover_health::woundIndex(0.0f) == 0);
	CHECK(mover_health::woundIndex(-1.0f) == 0);
	CHECK(mover_health::woundIndex(2.0f) == 2);
	CHECK(mover_health::woundIndex(6.0f) == 6);
	CHECK(mover_health::woundIndex(50.0f) == 6);
	CHECK(mover_health::woundIndex(std::numeric_limits<float>::quiet_NaN()) == 0);
}

}
