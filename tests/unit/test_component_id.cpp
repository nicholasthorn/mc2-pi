// tests/unit/test_component_id.cpp
//
// mclib/component_id.h: a compbase row's master ID must be a number in the
// string table's range, or the row is refused.

#include "doctest.h"

#include "component_id.h"

TEST_SUITE("ComponentId")
{

TEST_CASE("stock ids parse")
{
	CHECK(parseMasterComponentId("0") == 0L);
	CHECK(parseMasterComponentId("115") == 115L);
	CHECK(parseMasterComponentId("999") == 999L);
	CHECK(parseMasterComponentId("42 ") == 42L);		// trailing text is the old atoi's
}

TEST_CASE("missing, non-numeric and out-of-range ids are refused")
{
	CHECK_FALSE(parseMasterComponentId(nullptr));		// a blank line: strtok gives NULL
	CHECK_FALSE(parseMasterComponentId(""));
	CHECK_FALSE(parseMasterComponentId("abc"));
	CHECK_FALSE(parseMasterComponentId("-1"));
	CHECK_FALSE(parseMasterComponentId("1000"));		// the abbreviation range
	CHECK_FALSE(parseMasterComponentId("99999999999999999999"));
}

} // TEST_SUITE("ComponentId")
