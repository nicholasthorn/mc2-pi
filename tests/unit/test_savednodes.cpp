// tests/unit/test_savednodes.cpp
//
// A mech's weapon nodes in its save record (mclib/savednodes.h). The record
// used to get the first 10 bytes of each array, not the first 10 nodes: after
// a load every mount from the third on could fire at once.
#include "doctest.h"

#include "savednodes.h"

#include <algorithm>
#include <iterator>

using mc2::save::loadNodes;
using mc2::save::saveNodes;

TEST_SUITE("SavedNodes") {

TEST_CASE("every node comes back")
{
	const float recycle[5] = {0.0f, 0.25f, 0.1f, 1.5f, 0.05f};
	float record[10];
	std::fill(std::begin(record), std::end(record), 9.0f);
	saveNodes(record, recycle);
	CHECK(record[5] == 0.0f);
	CHECK(record[9] == 0.0f);

	float loaded[5] = {};
	loadNodes(loaded, record);
	CHECK(std::equal(std::begin(recycle), std::end(recycle), loaded));
}

TEST_CASE("a model with more nodes than the record saves the first ones")
{
	long used[12];
	for (long i = 0; i < 12; ++i)
		used[i] = i + 1;
	long record[10];
	saveNodes(record, used);
	CHECK(record[9] == 10);

	long loaded[12] = {};
	loadNodes(loaded, record);
	CHECK(loaded[9] == 10);
	CHECK(loaded[10] == 0);
	CHECK(loaded[11] == 0);
}

TEST_CASE("a model without nodes saves zeros and loads nothing")
{
	float record[10];
	saveNodes(record, {});
	CHECK(std::all_of(std::begin(record), std::end(record), [](float f) { return f == 0.0f; }));
	loadNodes({}, record);
}

} // TEST_SUITE
