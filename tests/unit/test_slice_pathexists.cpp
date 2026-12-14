// tests/unit/test_slice_pathexists.cpp
//
// GlobalMap::setPathExists and getPathExists (mclib/move.cpp), compiled from a
// source slice against a stub map. Ported from the Vulkan remaster
// (0d444e1ce): the table packs four areas' reachability into each byte, two
// bits each. getPathExists returned the masked bits without shifting them
// down, so for three areas in four it never equalled the values mover.cpp
// compares it with, and a goal cell in an unreachable area was not avoided.

#include "doctest.h"

#include <vector>

namespace
{

// as in mclib/move.h
constexpr unsigned char GLOBALPATH_EXISTS_UNKNOWN = 0;
constexpr unsigned char GLOBALPATH_EXISTS_TRUE = 1;
constexpr unsigned char GLOBALPATH_EXISTS_FALSE = 2;

struct GlobalMap
{
	unsigned char* pathExistsTable = nullptr;
	long numAreas = 0;

	void setPathExists(long fromArea, long toArea, unsigned char set);
	unsigned char getPathExists(long fromArea, long toArea);
};

#include "path_exists.inc"

// A table for numAreas areas, sized as GlobalMap::clearPathExistsTable does.
struct Table
{
	GlobalMap map;
	std::vector<unsigned char> bytes;
	explicit Table(long numAreas) : bytes(static_cast<size_t>((numAreas / 4 + 1) * numAreas), GLOBALPATH_EXISTS_UNKNOWN)
	{
		map.numAreas = numAreas;
		map.pathExistsTable = bytes.data();
	}
};

} // namespace

TEST_CASE("getPathExists: reads back what setPathExists stored, for every slot in a byte")
{
	Table table(10);
	for (long to = 0; to < 10; to++)
	{
		CAPTURE(to);
		CHECK(table.map.getPathExists(3, to) == GLOBALPATH_EXISTS_UNKNOWN);
		table.map.setPathExists(3, to, GLOBALPATH_EXISTS_FALSE);
		CHECK(table.map.getPathExists(3, to) == GLOBALPATH_EXISTS_FALSE);
		table.map.setPathExists(3, to, GLOBALPATH_EXISTS_TRUE);
		CHECK(table.map.getPathExists(3, to) == GLOBALPATH_EXISTS_TRUE);
	}
}

TEST_CASE("getPathExists: one area's value leaves its neighbours in the byte alone")
{
	Table table(8);
	table.map.setPathExists(1, 5, GLOBALPATH_EXISTS_FALSE);
	table.map.setPathExists(1, 6, GLOBALPATH_EXISTS_TRUE);
	CHECK(table.map.getPathExists(1, 4) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(table.map.getPathExists(1, 5) == GLOBALPATH_EXISTS_FALSE);
	CHECK(table.map.getPathExists(1, 6) == GLOBALPATH_EXISTS_TRUE);
	CHECK(table.map.getPathExists(1, 7) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(table.map.getPathExists(5, 1) == GLOBALPATH_EXISTS_UNKNOWN);
}

TEST_CASE("getPathExists: no table or a negative area is unknown")
{
	GlobalMap empty;
	CHECK(empty.getPathExists(0, 0) == GLOBALPATH_EXISTS_UNKNOWN);
	Table table(4);
	CHECK(table.map.getPathExists(-1, 0) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(table.map.getPathExists(0, -1) == GLOBALPATH_EXISTS_UNKNOWN);
}
