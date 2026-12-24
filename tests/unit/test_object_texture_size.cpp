// tests/unit/test_object_texture_size.cpp: which size's folder an object
// texture is read from, and that it is looked for once (mclib/object_texture_size.h).

#include "doctest.h"

#include "object_texture_size.h"

#include <vector>

TEST_SUITE("ObjectTextureSizes")
{

TEST_CASE("the configured size comes first, then the largest that has it")
{
	const auto among = [](std::vector<int> there) {
		return [there](int size) {
			for (const int s : there)
				if (s == size)
					return true;
			return false;
		};
	};
	CHECK(ObjectTextureSizes::search(128, among({ 512, 128 })) == 128);
	CHECK(ObjectTextureSizes::search(128, among({ 64, 256, 512 })) == 512);
	CHECK(ObjectTextureSizes::search(512, among({ 16, 64 })) == 64);
	CHECK(ObjectTextureSizes::search(1024, among({ 1024 })) == 1024);
	CHECK(ObjectTextureSizes::search(128, among({})) == 0);
}

TEST_CASE("each folder is asked at most once")
{
	std::vector<int> asked;
	ObjectTextureSizes::search(128, [&](int size) { asked.push_back(size); return false; });
	CHECK(asked == std::vector<int>{ 128, 512, 256, 64, 32, 16 });
}

TEST_CASE("a found and a missing texture are both looked for once")
{
	ObjectTextureSizes sizes;
	int asks = 0;
	const auto at64 = [&](int size) { asks++; return size == 64; };
	const auto nowhere = [&](int) { asks++; return false; };

	CHECK(sizes.find("tree.tga", 64, at64) == 64);
	CHECK(sizes.find("clump.tga", 64, nowhere) == 0);
	CHECK(asks == 7);
	CHECK(sizes.find("tree.tga", 64, at64) == 64);
	CHECK(sizes.find("clump.tga", 64, nowhere) == 0);
	CHECK(asks == 7);

	// the size is an option: the other one has its own answer
	CHECK(sizes.find("tree.tga", 16, nowhere) == 0);
	CHECK(asks == 13);
	CHECK(sizes.find("tree.tga", 64, at64) == 64);

	// the next mission may find other files
	sizes.clear();
	CHECK(sizes.find("clump.tga", 64, at64) == 64);
	CHECK(asks == 14);
}

} // TEST_SUITE
