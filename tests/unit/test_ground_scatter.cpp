// ground_scatter.h: render-only ground cover placement (GROUND-DETAIL.md,
// layer a). Every machine must place the same items, so the hash is pinned
// to fixed values, and placement depends on nothing but its inputs.

#include "doctest.h"

#include "mclib/ground_scatter.h"

#include <cmath>
#include <vector>

using namespace ground_scatter;

namespace {

std::vector<Item> cell (int32_t cx, int32_t cy, Ground g, float density = 1.0f, uint32_t seed = 7u)
{
	std::vector<Item> out;
	itemsInCell(cx, cy, cx * 15.0f, cy * 15.0f, 15.0f, g, density, seed,
				[&](const Item& it) { out.push_back(it); });
	return out;
}

} // namespace

TEST_SUITE("GroundScatter")
{
TEST_CASE("the hash is pinned, so every platform places the same items")
{
	CHECK(hash32(0u) == 0u);
	CHECK(hash32(1u) == 0x688990c0u);
	CHECK(hash32(0xdeadbeefu) == 0xe628c683u);
	CHECK(cellHash(3, -4, 9u) == cellHash(3, -4, 9u));
	CHECK(cellHash(3, -4, 9u) != cellHash(-4, 3, 9u));
}

TEST_CASE("mapSeed: from the map's name, case-blind, different for different maps")
{
	CHECK(mapSeed("mc2_01") == mapSeed("MC2_01"));
	CHECK(mapSeed("mc2_01") != mapSeed("mc2_02"));
	CHECK(mapSeed("") == 2166136261u);	// FNV-1a's offset basis
}

TEST_CASE("roll is in [0, 1)")
{
	uint32_t h = 12345u;
	for (int i = 0; i < 10000; ++i)
	{
		const float r = roll(h);
		CHECK(r >= 0.0f);
		CHECK(r < 1.0f);
	}
}

TEST_CASE("a cell's items depend only on its inputs")
{
	const std::vector<Item> a = cell(10, 20, Ground::Soft);
	const std::vector<Item> b = cell(10, 20, Ground::Soft);
	REQUIRE(a.size() == b.size());
	for (size_t i = 0; i < a.size(); ++i)
	{
		CHECK(a[i].kind == b[i].kind);
		CHECK(a[i].x == b[i].x);
		CHECK(a[i].y == b[i].y);
		CHECK(a[i].size == b[i].size);
	}
}

TEST_CASE("no ground class, no items")
{
	for (int i = 0; i < 200; ++i)
		CHECK(cell(i, -i, Ground::None).empty());
}

TEST_CASE("density 0 places nothing")
{
	for (int i = 0; i < 200; ++i)
		CHECK(cell(i, i * 3, Ground::Hard, 0.0f).empty());
}

TEST_CASE("items stay inside their cell, with sizes in each kind's range")
{
	for (int cy = -20; cy < 20; ++cy)
		for (int cx = -20; cx < 20; ++cx)
			for (const Item& it : cell(cx, cy, Ground::Rocky))
			{
				CHECK(it.x >= cx * 15.0f);
				CHECK(it.x <= cx * 15.0f + 15.0f);
				CHECK(it.y >= cy * 15.0f);
				CHECK(it.y <= cy * 15.0f + 15.0f);
				const Range r = sizeRange(it.kind);
				CHECK(it.size >= r.lo);
				CHECK(it.size <= r.hi);
				CHECK(it.yaw >= 0.0f);
				CHECK(it.yaw < 6.2832f);
			}
}

TEST_CASE("most stones are small: sizes lean to the bottom of the range")
{
	int small = 0, total = 0;
	for (int cy = 0; cy < 100; ++cy)
		for (int cx = 0; cx < 100; ++cx)
			for (const Item& it : cell(cx, cy, Ground::Rocky))
				if (it.kind == Kind::Rock)
				{
					const Range r = sizeRange(it.kind);
					small += (it.size < 0.5f * (r.lo + r.hi)) ? 1 : 0;
					++total;
				}
	REQUIRE(total > 100);
	CHECK(small > total * 6 / 10);
}

TEST_CASE("the counts over a large area follow the table, scaled by density")
{
	auto count = [](Ground g, float density, Kind k) {
		int n = 0;
		for (int cy = 0; cy < 200; ++cy)
			for (int cx = 0; cx < 200; ++cx)
				for (const Item& it : cell(cx, cy, g, density))
					n += (it.kind == k) ? 1 : 0;
		return n;
	};
	const float cells = 200.0f * 200.0f;
	// the clump field thins most cells and fills a few: over 40000 cells the
	// mean is a fixed share of the table's value, and density scales it
	const float table = densityFor(Ground::Hard).perCell[static_cast<int>(Kind::Pebble)];
	const int full = count(Ground::Hard, 1.0f, Kind::Pebble);
	const float perCell = full / cells;
	CHECK(perCell > 0.3f * table);
	CHECK(perCell < 1.5f * table);
	const int half = count(Ground::Hard, 0.5f, Kind::Pebble);
	CHECK(static_cast<float>(half) == doctest::Approx(0.5f * full).epsilon(0.08));
}

TEST_CASE("stones gather: many cells are bare, some dense")
{
	int bare = 0, dense = 0;
	for (int cy = 0; cy < 100; ++cy)
		for (int cx = 0; cx < 100; ++cx)
		{
			const size_t n = cell(cx, cy, Ground::Hard).size();
			bare += (n == 0) ? 1 : 0;
			dense += (n >= 6) ? 1 : 0;
		}
	CHECK(bare > 2000);	// an even sprinkle at this density leaves almost none bare
	CHECK(dense > 300);
}

TEST_CASE("the clump field is smooth: no step at a patch's edge")
{
	for (int cy = -40; cy < 40; ++cy)
		for (int cx = -40; cx < 40; ++cx)
		{
			const float a = clumpField(cx, cy, 5u);
			CHECK(a >= 0.0f);
			CHECK(a <= 1.0f);
			CHECK(std::fabs(clumpField(cx + 1, cy, 5u) - a) < 0.35f);
			CHECK(std::fabs(clumpField(cx, cy + 1, 5u) - a) < 0.35f);
		}
}

TEST_CASE("fade: full inside 70 percent of the reach, nothing past it, smooth between")
{
	CHECK(fadeScale(0.0f, 100.0f) == 1.0f);
	CHECK(fadeScale(70.0f, 100.0f) == 1.0f);
	CHECK(fadeScale(100.0f, 100.0f) == 0.0f);
	CHECK(fadeScale(150.0f, 100.0f) == 0.0f);
	const float mid = fadeScale(85.0f, 100.0f);
	CHECK(mid > 0.4f);
	CHECK(mid < 0.6f);
	CHECK(fadeScale(80.0f, 100.0f) > fadeScale(90.0f, 100.0f));
}

TEST_CASE("groundClass: soft, hard and rocky ground; nothing on water, concrete or cement")
{
	CHECK(groundClass(TerrainKind::Grass) == Ground::Soft);
	CHECK(groundClass(TerrainKind::Moss) == Ground::Soft);
	CHECK(groundClass(TerrainKind::Dirt) == Ground::Hard);
	CHECK(groundClass(TerrainKind::Mountain) == Ground::Rocky);
	CHECK(groundClass(TerrainKind::Water) == Ground::None);
	CHECK(groundClass(TerrainKind::Concrete) == Ground::None);
	CHECK(groundClass(TerrainKind::Other) == Ground::None);
}
}
