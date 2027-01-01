// tests/unit/test_objectblock.cpp
//
// code/objectblock.h: the terrain block a placed object is counted in. After
// the Vulkan remaster's 9fef73e786: an object off the map wrote past the block
// table. Theirs moves every tile off the map; ours only one past the table.

#include "doctest.h"

#include "objectblock.h"

#include <climits>
#include <initializer_list>

TEST_CASE("object block: every tile on the map keeps its block and vertex")
{
	constexpr int blocksSide = 3;
	for (int row = 0; row < 60; row++)
	{
		for (int col = 0; col < 60; col++)
		{
			const mc2::ObjectBlock place = mc2::objectBlock(row, col, blocksSide);
			REQUIRE(place.block == (row / 20) * blocksSide + col / 20);
			REQUIRE(place.vertex == (row % 20) * 20 + col % 20);
			REQUIRE_FALSE(place.moved);
		}
	}
}

TEST_CASE("object block: just off the side keeps the block it always had")
{
	const mc2::ObjectBlock place = mc2::objectBlock(5, 60, 3);
	CHECK(place.block == 3);
	CHECK_FALSE(place.moved);
}

TEST_CASE("object block: past the table goes to the nearest block")
{
	CHECK(mc2::objectBlock(60, 5, 3).block == 6);
	CHECK(mc2::objectBlock(-45, 25, 3).block == 1);
	for (int row : {INT_MIN, -1000, 60, INT_MAX})
	{
		for (int col : {INT_MIN, -1000, 0, 59, 1000, INT_MAX})
		{
			CAPTURE(row);
			CAPTURE(col);
			const mc2::ObjectBlock place = mc2::objectBlock(row, col, 3);
			CHECK(place.block >= 0);
			CHECK(place.block < 9);
			if (place.moved)
			{
				CHECK(place.vertex >= 0);
				CHECK(place.vertex < 400);
			}
		}
	}
}
