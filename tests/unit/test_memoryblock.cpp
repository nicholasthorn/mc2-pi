// tests/unit/test_memoryblock.cpp
//
// Stuff::MemoryBlock, the fixed-size record pool behind Stuff's chains,
// slots and MLR's meshes. Its blocks come from new(heap) BYTE[] (an array
// new) and must go back with delete[] on a BYTE*: they went back with a
// scalar delete on MemoryBlockHeader*, which the sanitized run (ASan's
// alloc_dealloc_mismatch check, on by default) reports. These cases grow a
// block, free records, collapse and destroy it, so that run covers every
// path that releases a block.

#include "doctest.h"

#include "stuff/stuff.hpp"

#include <cstdint>
#include <cstring>
#include <vector>

namespace
{

// a record big enough for the free-list link (MemoryBlockBase checks this)
struct Record
{
	uint64_t a;
	uint64_t b;
};

} // namespace

TEST_SUITE("MemoryBlock")
{
	TEST_CASE("records are distinct and writable across grown blocks")
	{
		Stuff::MemoryBlockOf<Record> pool(2, 2, "test pool");
		std::vector<Record*> records;
		for (int i = 0; i < 7; ++i)	// 2 in the first block, then 3 more blocks
		{
			Record* r = pool.New();
			REQUIRE(r != nullptr);
			r->a = static_cast<uint64_t>(i);
			r->b = ~static_cast<uint64_t>(i);
			records.push_back(r);
		}
		for (size_t i = 0; i < records.size(); ++i)
		{
			CHECK(records[i]->a == i);
			CHECK(records[i]->b == ~static_cast<uint64_t>(i));
			for (size_t j = i + 1; j < records.size(); ++j)
				CHECK(records[i] != records[j]);
		}
		// the pool's destructor releases all four blocks
	}

	TEST_CASE("a deleted record is reused")
	{
		Stuff::MemoryBlockOf<Record> pool(4, 4, "test pool");
		Record* first = pool.New();
		Record* second = pool.New();
		pool.Delete(first);
		CHECK(pool.New() == first);
		pool.Delete(second);
	}

	TEST_CASE("collapsing releases emptied blocks")
	{
		Stuff::MemoryBlockOf<Record> pool(2, 2, "test pool");
		std::vector<Record*> records;
		for (int i = 0; i < 8; ++i)
			records.push_back(pool.New());
		// free everything past the first block, so the grown blocks are empty
		for (size_t i = 2; i < records.size(); ++i)
			pool.Delete(records[i]);
		Stuff::MemoryBlockBase::CollapseBlocks();

		// the pool still hands out good records afterwards
		Record* r = pool.New();
		REQUIRE(r != nullptr);
		r->a = 42;
		CHECK(r->a == 42);
		CHECK(records[0] != r);
		CHECK(records[1] != r);
	}
}
