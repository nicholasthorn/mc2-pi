// ground_scatter.h -- placement of render-only ground cover: stones from
// pebbles to boulders, grass tufts and small bushes (GROUND-DETAIL.md,
// layer a).
//
// Pure logic: no GL, no game state, no shared random number generator. An
// item comes from a hash of its cell's map coordinates and the map's seed, so
// every machine places the same ground and the simulation never sees it.
// Integer hashing only: the same bits on every platform (tested).
#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ground_scatter {

enum class Kind : uint8_t { Pebble, Rock, Boulder, Tuft, Bush, Count };
constexpr int KIND_COUNT = static_cast<int>(Kind::Count);

// What grows or lies on a cell, from its terrain type
enum class Ground : uint8_t { None, Soft, Hard, Rocky };

// The terrain types placement tells apart; the engine maps its MC_*_TYPE
// onto these (groundcover.cpp), so this header needs no engine header
enum class TerrainKind : uint8_t { Grass, Moss, ForestFloor, Tundra, Mud, Dirt, Ash, Mountain, Cliff, Other };

inline Ground groundClass (TerrainKind t)
{
	switch (t)
	{
		case TerrainKind::Grass: case TerrainKind::Moss: case TerrainKind::ForestFloor:
		case TerrainKind::Tundra: case TerrainKind::Mud:
			return Ground::Soft;
		case TerrainKind::Dirt: case TerrainKind::Ash:
			return Ground::Hard;
		case TerrainKind::Mountain: case TerrainKind::Cliff:
			return Ground::Rocky;
		default:	// water, concrete and cement, slime, none (Other)
			return Ground::None;
	}
}

// Expected items of each kind in one cell, before clumping
struct Density
{
	float perCell[KIND_COUNT];
};

inline const Density& densityFor (Ground g)
{
	//                 pebble rock   boulder tuft   bush
	static const Density none  {{ 0.0f, 0.0f,  0.0f,   0.0f,  0.0f  }};
	static const Density soft  {{ 0.9f, 0.18f, 0.015f, 2.2f,  0.03f }};
	static const Density hard  {{ 2.0f, 0.45f, 0.05f,  0.35f, 0.02f }};
	static const Density rocky {{ 1.5f, 0.8f,  0.12f,  0.1f,  0.0f  }};
	switch (g)
	{
		case Ground::Soft:  return soft;
		case Ground::Hard:  return hard;
		case Ground::Rocky: return rocky;
		default:            return none;
	}
}

// Size in metres: width for stones and bushes, height for tufts
struct Range { float lo, hi; };

inline Range sizeRange (Kind k)
{
	static const Range r[KIND_COUNT] = {
		{ 0.12f, 0.35f }, { 0.4f, 1.1f }, { 1.4f, 3.8f }, { 0.25f, 0.6f }, { 0.7f, 1.8f } };
	return r[static_cast<int>(k)];
}

struct Item
{
	Kind kind;
	float x, y;      // world units
	float size;      // metres
	float yaw;       // radians, 0 to 2 pi
	float shape;     // 0..1: picks the mesh variant
	float tint;      // 0..1: colour variation
};

// Murmur3's finaliser: 0 maps to 0, every bit of the input reaches the output
inline uint32_t hash32 (uint32_t x)
{
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	return x;
}

inline uint32_t cellHash (int32_t cx, int32_t cy, uint32_t salt)
{
	return hash32(static_cast<uint32_t>(cx) * 0x9e3779b1u ^ hash32(static_cast<uint32_t>(cy) + 0x632be5abu + salt));
}

// FNV-1a of the map's name, ASCII case folded (the engine's file names are
// case-blind)
inline uint32_t mapSeed (std::string_view name)
{
	uint32_t h = 2166136261u;
	for (char c : name)
	{
		const unsigned char u = static_cast<unsigned char>(c);
		h ^= (u >= 'A' && u <= 'Z') ? static_cast<uint32_t>(u - 'A' + 'a') : u;
		h *= 16777619u;
	}
	return h;
}

// 0 to just under 1 from the hash, and the hash moves on
inline float roll (uint32_t& h)
{
	h = hash32(h + 0x6d2b79f5u);
	return static_cast<float>(h & 0xffffffu) / 16777216.0f;
}

// A smooth 0..1 field over 8-cell patches: bilinear (smoothstep) between
// hashed lattice corners, so patches have soft edges, not square ones
inline float clumpField (int32_t cx, int32_t cy, uint32_t salt)
{
	// floor division, so negative cells join the right patch
	const int32_t gx = (cx >= 0) ? cx / 8 : -((7 - cx) / 8);
	const int32_t gy = (cy >= 0) ? cy / 8 : -((7 - cy) / 8);
	const float fx = static_cast<float>(cx - gx * 8) / 8.0f;
	const float fy = static_cast<float>(cy - gy * 8) / 8.0f;
	auto at = [salt](int32_t x, int32_t y) { return static_cast<float>(cellHash(x, y, salt) & 0xffffu) / 65535.0f; };
	const float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
	const float a = at(gx, gy) + (at(gx + 1, gy) - at(gx, gy)) * sx;
	const float b = at(gx, gy + 1) + (at(gx + 1, gy + 1) - at(gx, gy + 1)) * sx;
	return a + (b - a) * sy;
}

// The items of cell (cx, cy), cellSize world units on a side with its corner
// at (x0, y0), scaled by density (1 is the table). Calls emit(const Item&)
// for each and returns how many.
template <class Emit>
int itemsInCell (int32_t cx, int32_t cy, float x0, float y0, float cellSize,
				 Ground g, float density, uint32_t seed, Emit&& emit)
{
	const Density& d = densityFor(g);
	int n = 0;
	for (int k = 0; k < KIND_COUNT; ++k)
	{
		if (d.perCell[k] <= 0.0f || density <= 0.0f)
			continue;
		uint32_t h = cellHash(cx, cy, seed + static_cast<uint32_t>(k) * 0x1000193u);
		// most patches bare, a few dense: an even sprinkle reads as fake
		const float clump = clumpField(cx, cy, seed + 0xc1u + static_cast<uint32_t>(k));
		const float c = std::clamp((clump - 0.4f) / 0.4f, 0.0f, 1.0f);
		const float expected = d.perCell[k] * density * 3.0f * c * c;
		int count = static_cast<int>(expected);
		if (roll(h) < expected - static_cast<float>(count))
			++count;
		const Range r = sizeRange(static_cast<Kind>(k));
		for (int i = 0; i < count; ++i)
		{
			Item it;
			it.kind = static_cast<Kind>(k);
			it.x = x0 + roll(h) * cellSize;
			it.y = y0 + roll(h) * cellSize;
			const float u = roll(h);
			it.size = r.lo + (r.hi - r.lo) * u * u;	// most are small
			it.yaw = roll(h) * 6.2831853f;
			it.shape = roll(h);
			it.tint = roll(h);
			emit(it);
			++n;
		}
	}
	return n;
}

// Scale of an item at distance d of its kind's reach: whole inside 70
// percent of it, shrinking smoothly into the ground to nothing at the reach,
// so nothing pops. The shader does this (gos_ground_cover.vert); this is its
// statement, pinned by the tests
inline float fadeScale (float d, float reach)
{
	if (d >= reach)
		return 0.0f;
	const float t = std::clamp((d - 0.7f * reach) / (0.3f * reach), 0.0f, 1.0f);
	return 1.0f - t * t * (3.0f - 2.0f * t);
}

} // namespace ground_scatter
