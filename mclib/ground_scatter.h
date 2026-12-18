// ground_scatter.h -- placement of render-only ground cover (GROUND-DETAIL.md,
// layer a). Pure logic: no GL, no game state, no shared random number
// generator. Every item comes from a hash of its cell's map coordinates, so
// every machine sees the same ground and the simulation never notices.
#pragma once

#include <algorithm>
#include <cstdint>

namespace ground_scatter {

enum class Kind : uint8_t { Pebble, Rock, Boulder, Tuft, Bush, Count };

// Expected items of each kind in one cell, by ground class
struct Density
{
	float perCell[static_cast<int>(Kind::Count)];
};

enum class Ground : uint8_t { None, Soft, Hard, Rocky };

struct Item
{
	Kind kind;
	float x, y;      // world units, inside the cell
	float size;      // metres: height for tufts and bushes, width for stones
	float yaw;       // radians
	float shape;     // 0..1, picks the mesh's jitter
	float tint;      // 0..1, colour variation
};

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

// 0..1 from the hash, then the next hash
inline float roll (uint32_t& h)
{
	h = hash32(h + 0x6d2b79f5u);
	return static_cast<float>(h & 0xffffffu) / 16777216.0f;
}

inline const Density& densityFor (Ground g)
{
	//               pebble rock  boulder tuft  bush
	static const Density none  {{ 0.0f, 0.0f,  0.0f,  0.0f, 0.0f }};
	static const Density soft  {{ 0.9f, 0.18f, 0.015f, 2.2f, 0.03f }};
	static const Density hard  {{ 2.0f, 0.45f, 0.05f,  0.35f, 0.02f }};
	static const Density rocky {{ 1.5f, 0.8f,  0.12f,  0.1f, 0.0f }};
	switch (g)
	{
		case Ground::Soft:  return soft;
		case Ground::Hard:  return hard;
		case Ground::Rocky: return rocky;
		default:            return none;
	}
}

// Size range in metres, the small end most likely (u squared, as the remaster)
inline float sizeFor (Kind k, float u)
{
	static const float lo[] = { 0.12f, 0.4f, 1.4f, 0.25f, 0.7f };
	static const float hi[] = { 0.35f, 1.1f, 3.8f, 0.6f,  1.8f };
	const int i = static_cast<int>(k);
	return lo[i] + (hi[i] - lo[i]) * u * u;
}

// A smooth 0..1 field over 8-cell patches: bilinear between hashed lattice
// corners, so patches have soft edges, not square ones
inline float clumpField (int32_t cx, int32_t cy, uint32_t salt)
{
	const int32_t gx = cx >> 3, gy = cy >> 3;
	const float fx = static_cast<float>(cx & 7) / 8.0f, fy = static_cast<float>(cy & 7) / 8.0f;
	auto at = [&](int32_t x, int32_t y) { return static_cast<float>(cellHash(x, y, salt) & 0xffffu) / 65535.0f; };
	const float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
	const float a = at(gx, gy) + (at(gx + 1, gy) - at(gx, gy)) * sx;
	const float b = at(gx, gy + 1) + (at(gx + 1, gy + 1) - at(gx, gy + 1)) * sx;
	return a + (b - a) * sy;
}

// The items of cell (cx, cy), cellSize world units on a side with its
// corner at (x0, y0), scaled by density (1 is the table above). Calls
// emit(const Item&) for each; returns how many.
template <class Emit>
int itemsInCell (int32_t cx, int32_t cy, float x0, float y0, float cellSize,
				 Ground g, float density, uint32_t mapSeed, Emit&& emit)
{
	const Density& d = densityFor(g);
	int n = 0;
	for (int k = 0; k < static_cast<int>(Kind::Count); ++k)
	{
		uint32_t h = cellHash(cx, cy, mapSeed + static_cast<uint32_t>(k) * 0x1000193u);
		// clumping: a slow field lifts or thins the count, so stones gather
		const float clump = clumpField(cx, cy, mapSeed + 0xc1u + static_cast<uint32_t>(k));
		// most patches bare, a few dense: the remaster's lesson (even
		// sprinkling read as fake)
		const float c = std::clamp((clump - 0.4f) / 0.4f, 0.0f, 1.0f);
		const float expected = d.perCell[k] * density * 3.0f * c * c;
		int count = static_cast<int>(expected);
		if (roll(h) < expected - static_cast<float>(count))
			++count;
		for (int i = 0; i < count; ++i)
		{
			Item it;
			it.kind = static_cast<Kind>(k);
			it.x = x0 + roll(h) * cellSize;
			it.y = y0 + roll(h) * cellSize;
			it.size = sizeFor(it.kind, roll(h));
			it.yaw = roll(h) * 6.2831853f;
			it.shape = roll(h);
			it.tint = roll(h);
			emit(it);
			++n;
		}
	}
	return n;
}

} // namespace ground_scatter
