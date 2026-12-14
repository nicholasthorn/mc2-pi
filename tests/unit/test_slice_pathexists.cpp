// tests/unit/test_slice_pathexists.cpp
//
// GlobalMap's reachability cache (mclib/move.cpp), compiled from source slices
// against a stub map. Ported from the Vulkan remaster (0d444e1ce): the table
// packs four areas' reachability into each byte, two bits each. getPathExists
// returned the masked bits without shifting them down, so for three areas in
// four it never equalled the values mover.cpp compares it with, and a goal
// cell in an unreachable area was not avoided.
//
// With the answers read back correctly they also have to be right for the unit
// asking: calcPath opens a team's own gates only, so each team (and no team)
// keeps its own table, and a gate that changes team clears them all.

#include "doctest.h"

#include <cstdlib>	// malloc, free: the slice uses them unqualified
#include <cstring>
#include <vector>

namespace
{

// as in mclib/move.h
constexpr unsigned char GLOBALPATH_EXISTS_UNKNOWN = 0;
constexpr unsigned char GLOBALPATH_EXISTS_TRUE = 1;
constexpr unsigned char GLOBALPATH_EXISTS_FALSE = 2;
constexpr long NUM_PATH_EXISTS_TABLES = 9;

struct GlobalMapArea
{
	char teamID = -1;
	long numDoors = 0;
};
using GlobalMapAreaPtr = GlobalMapArea*;
struct DoorInfo
{
	long doorIndex;
};
using DoorInfoPtr = DoorInfo*;
struct GlobalMapDoor
{
	char teamID = -1;
};

struct GlobalMap
{
	unsigned char* pathExistsTables[NUM_PATH_EXISTS_TABLES] = {};
	bool pathExistsStored = false;
	long numAreas = 0;
	char moverTeamID = -1;
	GlobalMapArea* areas = nullptr;
	DoorInfoPtr* areas_doors = nullptr;
	GlobalMapDoor* doors = nullptr;

	~GlobalMap() { freePathExistsTables(); }
	long pathExistsRowWidth(void) { return numAreas / 4 + 1; } // as in mclib/move.h
	void clearPathExistsTable(void);
	void freePathExistsTables(void);
	unsigned char* pathExistsTableForMover(bool create);
	void setPathExists(long fromArea, long toArea, unsigned char set);
	unsigned char getPathExists(long fromArea, long toArea);
	void setAreaTeamID(long area, char teamID);
};

#include "path_exists.inc"
#include "area_team.inc"

void withAreas(GlobalMap& map, long numAreas)
{
	map.numAreas = numAreas;
}

} // namespace

TEST_CASE("getPathExists: reads back what setPathExists stored, for every slot in a byte")
{
	GlobalMap map;
	withAreas(map, 10);
	for (long to = 0; to < 10; to++)
	{
		CAPTURE(to);
		CHECK(map.getPathExists(3, to) == GLOBALPATH_EXISTS_UNKNOWN);
		map.setPathExists(3, to, GLOBALPATH_EXISTS_FALSE);
		CHECK(map.getPathExists(3, to) == GLOBALPATH_EXISTS_FALSE);
		map.setPathExists(3, to, GLOBALPATH_EXISTS_TRUE);
		CHECK(map.getPathExists(3, to) == GLOBALPATH_EXISTS_TRUE);
	}
}

TEST_CASE("getPathExists: one area's value leaves its neighbours in the byte alone")
{
	GlobalMap map;
	withAreas(map, 8);
	map.setPathExists(1, 5, GLOBALPATH_EXISTS_FALSE);
	map.setPathExists(1, 6, GLOBALPATH_EXISTS_TRUE);
	CHECK(map.getPathExists(1, 4) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(map.getPathExists(1, 5) == GLOBALPATH_EXISTS_FALSE);
	CHECK(map.getPathExists(1, 6) == GLOBALPATH_EXISTS_TRUE);
	CHECK(map.getPathExists(1, 7) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(map.getPathExists(5, 1) == GLOBALPATH_EXISTS_UNKNOWN);
}

TEST_CASE("getPathExists: no table or a negative area is unknown, and asking makes no table")
{
	GlobalMap empty;
	CHECK(empty.getPathExists(0, 0) == GLOBALPATH_EXISTS_UNKNOWN);
	GlobalMap map;
	withAreas(map, 4);
	CHECK(map.getPathExists(1, 2) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(map.pathExistsTables[0] == nullptr);
	map.setPathExists(1, 2, GLOBALPATH_EXISTS_TRUE);
	CHECK(map.getPathExists(-1, 0) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(map.getPathExists(0, -1) == GLOBALPATH_EXISTS_UNKNOWN);
}

TEST_CASE("getPathExists: each team keeps its own answers")
{
	GlobalMap map;
	withAreas(map, 6);
	map.moverTeamID = 0;
	map.setPathExists(2, 5, GLOBALPATH_EXISTS_FALSE);
	map.moverTeamID = 1;
	CHECK(map.getPathExists(2, 5) == GLOBALPATH_EXISTS_UNKNOWN);
	map.setPathExists(2, 5, GLOBALPATH_EXISTS_TRUE);
	map.moverTeamID = -1;
	CHECK(map.getPathExists(2, 5) == GLOBALPATH_EXISTS_UNKNOWN);
	map.moverTeamID = 0;
	CHECK(map.getPathExists(2, 5) == GLOBALPATH_EXISTS_FALSE);
	map.moverTeamID = 1;
	CHECK(map.getPathExists(2, 5) == GLOBALPATH_EXISTS_TRUE);
}

TEST_CASE("getPathExists: a team out of range stores nothing")
{
	GlobalMap map;
	withAreas(map, 4);
	for (char team : {char(8), char(-2)})
	{
		CAPTURE(int(team));
		map.moverTeamID = team;
		map.setPathExists(0, 1, GLOBALPATH_EXISTS_FALSE);
		CHECK(map.getPathExists(0, 1) == GLOBALPATH_EXISTS_UNKNOWN);
	}
	for (unsigned char* table : map.pathExistsTables)
		CHECK(table == nullptr);
}

TEST_CASE("clearPathExistsTable: forgets every team's answers")
{
	GlobalMap map;
	withAreas(map, 5);
	for (char team = -1; team < 8; team++)
	{
		map.moverTeamID = team;
		map.setPathExists(1, 3, GLOBALPATH_EXISTS_FALSE);
	}
	map.clearPathExistsTable();
	for (char team = -1; team < 8; team++)
	{
		CAPTURE(int(team));
		map.moverTeamID = team;
		CHECK(map.getPathExists(1, 3) == GLOBALPATH_EXISTS_UNKNOWN);
	}
}

TEST_CASE("setAreaTeamID: a gate changing team clears the answers, the same team keeps them")
{
	GlobalMapArea areas[2];
	areas[1].numDoors = 2;
	DoorInfo area1Doors[2] = {{0}, {1}};
	DoorInfoPtr areaDoors[2] = {nullptr, area1Doors};
	GlobalMapDoor doors[2];
	GlobalMap map;
	withAreas(map, 2);
	map.areas = areas;
	map.areas_doors = areaDoors;
	map.doors = doors;

	map.moverTeamID = 0;
	map.setAreaTeamID(1, 2);
	CHECK(areas[1].teamID == 2);
	CHECK(doors[0].teamID == 2);
	CHECK(doors[1].teamID == 2);

	map.setPathExists(0, 1, GLOBALPATH_EXISTS_FALSE);
	map.setAreaTeamID(1, 2);	// every frame, unchanged
	CHECK(map.getPathExists(0, 1) == GLOBALPATH_EXISTS_FALSE);
	map.setAreaTeamID(1, 0);	// captured
	CHECK(map.getPathExists(0, 1) == GLOBALPATH_EXISTS_UNKNOWN);
	CHECK(doors[1].teamID == 0);

	map.setPathExists(0, 1, GLOBALPATH_EXISTS_FALSE);
	map.setAreaTeamID(-1, 3);	// no area: nothing changes
	CHECK(map.getPathExists(0, 1) == GLOBALPATH_EXISTS_FALSE);
}

TEST_CASE("freePathExistsTables: every team's table goes, and a new one starts unknown")
{
	GlobalMap map;
	withAreas(map, 4);
	map.moverTeamID = 3;
	map.setPathExists(0, 1, GLOBALPATH_EXISTS_FALSE);
	map.moverTeamID = -1;
	map.setPathExists(0, 1, GLOBALPATH_EXISTS_TRUE);
	map.freePathExistsTables();
	for (unsigned char* table : map.pathExistsTables)
		CHECK(table == nullptr);
	withAreas(map, 12);	// a reloaded map of another size
	map.moverTeamID = 3;
	CHECK(map.getPathExists(0, 1) == GLOBALPATH_EXISTS_UNKNOWN);
	map.setPathExists(11, 11, GLOBALPATH_EXISTS_TRUE);
	CHECK(map.getPathExists(11, 11) == GLOBALPATH_EXISTS_TRUE);
}

TEST_CASE("clearPathExistsTable: a second clear with nothing stored since finds nothing to do")
{
	GlobalMap map;
	withAreas(map, 4);
	map.moverTeamID = 0;
	map.setPathExists(0, 1, GLOBALPATH_EXISTS_FALSE);
	CHECK(map.pathExistsStored);
	map.clearPathExistsTable();
	CHECK_FALSE(map.pathExistsStored);
	CHECK(map.getPathExists(0, 1) == GLOBALPATH_EXISTS_UNKNOWN);
	map.setPathExists(0, 2, GLOBALPATH_EXISTS_FALSE);
	map.clearPathExistsTable();
	CHECK(map.getPathExists(0, 2) == GLOBALPATH_EXISTS_UNKNOWN);
}
