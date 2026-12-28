// tests/unit/test_globalmap_limits.cpp
//
// The range checks a global move map applies to the counts it reads from a
// .pak (mclib/globalmap_limits.h). Ported from the Vulkan remaster
// (16704d09d, 7fd253df3): its cell limit, our stock area and door limits. Each count has its own case,
// so a limit cannot be loosened or dropped unseen.

#include "doctest.h"

#include "globalmap_limits.h"

#include <string>

namespace gm = mc2::globalmap;

namespace
{

// about the largest stock-sized map: 540 x 540 cells, 1,099 areas, 1,587 doors
gm::HeaderCounts largeStock()
{
	gm::HeaderCounts c;
	c.height = 540;
	c.width = 540;
	c.sectorHeight = 18;
	c.sectorWidth = 18;
	c.numAreas = 1099;
	c.numDoors = 1587;
	c.numDoorInfos = 3174;
	c.numDoorLinks = 38762;
	return c;
}

// MC2X's REAP3 maps: 300 tiles a side, so 900 x 900 cells (reap3m24, the
// most areas of them). #237 tied the cell limit to MAX_MAP_CELL_WIDTH (720)
// and refused all 24 of them.
gm::HeaderCounts mc2xReap3()
{
	gm::HeaderCounts c;
	c.height = 900;
	c.width = 900;
	c.sectorHeight = 30;
	c.sectorWidth = 30;
	c.numAreas = 3304;
	c.numDoors = 2786;
	c.numDoorInfos = 5572;
	c.numDoorLinks = 28976;
	return c;
}

} // namespace

TEST_CASE("globalmap: MC2X's 900 x 900 maps are accepted")
{
	CHECK(gm::rejectHeaderCounts(mc2xReap3()) == nullptr);
}

TEST_CASE("globalmap: the area cap refuses a count past the stock limit")
{
	CHECK(gm::areaCountInRange(0));
	CHECK(gm::areaCountInRange(gm::kMaxAreas));
	CHECK_FALSE(gm::areaCountInRange(gm::kMaxAreas + 1));
	CHECK_FALSE(gm::areaCountInRange(32768));	// past a short area id
	CHECK_FALSE(gm::areaCountInRange(-1));
}

TEST_CASE("globalmap: in-range headers are accepted, the limits themselves included")
{
	CHECK(gm::rejectHeaderCounts(largeStock()) == nullptr);

	gm::HeaderCounts top = largeStock();
	top.height = gm::kMaxCellsPerSide;
	top.width = gm::kMaxCellsPerSide;
	top.numAreas = gm::kMaxAreas;
	top.numDoors = gm::kMaxDoors;
	top.numDoorInfos = gm::kMaxAreas * gm::kMaxDoorsPerArea;
	top.numDoorLinks = (gm::kMaxDoors + gm::kDoorScratchLinks) * 2 * gm::kMaxLinksPerDoorSide;
	CHECK(gm::rejectHeaderCounts(top) == nullptr);
}

TEST_CASE("globalmap: each header count out of range is named and refused")
{
	struct Case
	{
		const char* name;
		void (*bad)(gm::HeaderCounts&);
	};
	const Case cases[] = {
		{"height", [](gm::HeaderCounts& c) { c.height = 0; }},
		{"height", [](gm::HeaderCounts& c) { c.height = gm::kMaxCellsPerSide + 1; }},
		{"width", [](gm::HeaderCounts& c) { c.width = -1; }},
		{"width", [](gm::HeaderCounts& c) { c.width = 1 << 20; }},
		{"sectorHeight", [](gm::HeaderCounts& c) { c.sectorHeight = -5; }},
		{"sectorHeight", [](gm::HeaderCounts& c) { c.sectorHeight = gm::kMaxCellsPerSide + 1; }},
		{"sectorWidth", [](gm::HeaderCounts& c) { c.sectorWidth = -5; }},
		{"sectorWidth", [](gm::HeaderCounts& c) { c.sectorWidth = gm::kMaxCellsPerSide + 1; }},
		{"numAreas", [](gm::HeaderCounts& c) { c.numAreas = -1; }},
		{"numAreas", [](gm::HeaderCounts& c) { c.numAreas = gm::kMaxAreas + 1; }},
		{"numDoors", [](gm::HeaderCounts& c) { c.numDoors = -1; }},
		{"numDoors", [](gm::HeaderCounts& c) { c.numDoors = gm::kMaxDoors + 1; }},
		{"numDoorInfos", [](gm::HeaderCounts& c) { c.numDoorInfos = -1; }},
		{"numDoorInfos", [](gm::HeaderCounts& c) { c.numDoorInfos = c.numAreas * gm::kMaxDoorsPerArea + 1; }},
		{"numDoorInfos", [](gm::HeaderCounts& c) { c.numAreas = 0; c.numDoorInfos = 1; }},
		{"numDoorLinks", [](gm::HeaderCounts& c) { c.numDoorLinks = -1; }},
		{"numDoorLinks", [](gm::HeaderCounts& c) {
			c.numDoorLinks = (c.numDoors + gm::kDoorScratchLinks) * 2 * gm::kMaxLinksPerDoorSide + 1; }},
		{"numDoorLinks", [](gm::HeaderCounts& c) { c.numDoors = 0; c.numDoorLinks = 2 * 2 * gm::kMaxLinksPerDoorSide + 1; }},
		{"numDoorLinks", [](gm::HeaderCounts& c) { c.numDoorLinks = 0x7fffffff; }},
	};
	for (const Case& tc : cases)
	{
		CAPTURE(tc.name);
		gm::HeaderCounts c = largeStock();
		tc.bad(c);
		const char* named = gm::rejectHeaderCounts(c);
		REQUIRE(named != nullptr);
		CHECK(std::string(named) == tc.name);
	}
}

TEST_CASE("a special area holds at most 49 cells")
{
	// the cells[] array of a gate, wall or land bridge (move.h); the old
	// build wrote cell 50 on into the next area
	CHECK(gm::specialAreaCellFits(0));
	CHECK(gm::specialAreaCellFits(gm::kMaxCellsPerSpecialArea - 1));
	CHECK_FALSE(gm::specialAreaCellFits(gm::kMaxCellsPerSpecialArea));
	CHECK_FALSE(gm::specialAreaCellFits(-1));
}

TEST_CASE("a save's door table is a copy: the map in play keeps its search values")
{
	struct Door { long parent, fromAreaIndex; unsigned long flags; long g, hPrime, fPrime; long area; };
	const Door doors[] = {{4, 1, 2, 10, 20, 30, 5}};

	const auto savedDoors = gm::doorsForSave(std::span<const Door>(doors));
	REQUIRE(savedDoors.size() == 1);
	CHECK(savedDoors[0].parent == 0);
	CHECK(savedDoors[0].flags == 0);
	CHECK(savedDoors[0].fPrime == 0);
	CHECK(savedDoors[0].area == 5);
	CHECK(doors[0].g == 10);
}
