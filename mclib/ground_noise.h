// ground_noise.h -- the tiling noise texture the terrain detail shader reads
// (GROUND-DETAIL.md, layer b): four smooth noises in one 256 x 256 RGBA8
// image, so the shader takes a texture read where it would otherwise hash.
//
//   R: large variation, 4 octaves from 8 cells across
//   G: medium variation, 3 octaves from 16 cells across
//   B: hue drift, one octave of 6 cells
//   A: ground relief, one octave of 16 cells (16 texels each, so its slopes
//      are smooth enough for the shader's finite differences)
//
// Pure logic: integer hashing, the same bits on every platform (tested).
#pragma once

#include "ground_scatter.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace ground_noise {

constexpr int SIZE = 256;

// Value noise that tiles over SIZE texels: `cells` lattice cells across,
// wrapped, quintic between them. 0..1.
inline float tileNoise (int x, int y, int cells, uint32_t salt)
{
	const float fx = static_cast<float>(x) * static_cast<float>(cells) / SIZE;
	const float fy = static_cast<float>(y) * static_cast<float>(cells) / SIZE;
	const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
	const float tx = fx - static_cast<float>(ix), ty = fy - static_cast<float>(iy);
	auto at = [cells, salt](int cx, int cy) {
		cx %= cells;
		cy %= cells;
		return static_cast<float>(ground_scatter::cellHash(cx, cy, salt) & 0xffffu) / 65535.0f;
	};
	auto quintic = [](float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
	const float ux = quintic(tx), uy = quintic(ty);
	const float a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * ux;
	const float b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * ux;
	return a + (b - a) * uy;
}

// Octaves of tileNoise, each twice as fine, half as strong; 0..1 round 0.5
inline float tileFbm (int x, int y, int cells, int octaves, uint32_t salt)
{
	float sum = 0.0f, weight = 0.5f, total = 0.0f;
	for (int o = 0; o < octaves; ++o)
	{
		sum += weight * tileNoise(x, y, cells << o, salt + static_cast<uint32_t>(o) * 0x9e37u);
		total += weight;
		weight *= 0.5f;
	}
	return sum / total;
}

// Spreads a noise clustered round 0.5 over most of 0..255
inline uint8_t toByte (float v, float contrast)
{
	const float s = std::clamp(0.5f + (v - 0.5f) * contrast, 0.0f, 1.0f);
	return static_cast<uint8_t>(s * 255.0f + 0.5f);
}

// SIZE x SIZE texels, R, G, B, A bytes each, row by row
inline std::vector<uint8_t> image ()
{
	std::vector<uint8_t> px(static_cast<size_t>(SIZE) * SIZE * 4);
	for (int y = 0; y < SIZE; ++y)
		for (int x = 0; x < SIZE; ++x)
		{
			uint8_t* p = &px[(static_cast<size_t>(y) * SIZE + x) * 4];
			p[0] = toByte(tileFbm(x, y, 8, 4, 0x1001u), 2.2f);
			p[1] = toByte(tileFbm(x, y, 16, 3, 0x2002u), 2.0f);
			p[2] = toByte(tileNoise(x, y, 6, 0x3003u), 1.4f);
			p[3] = toByte(tileNoise(x, y, 16, 0x4004u), 1.0f);
		}
	return px;
}

// The image as a 32-bit TGA file in memory, for gos_NewTextureFromMemory
inline std::vector<uint8_t> tga ()
{
	const std::vector<uint8_t> px = image();
	std::vector<uint8_t> out(18 + px.size());
	out[2] = 2;							// uncompressed true colour
	out[12] = SIZE & 0xff;
	out[13] = SIZE >> 8;
	out[14] = SIZE & 0xff;
	out[15] = SIZE >> 8;
	out[16] = 32;						// bits a pixel
	out[17] = 0x08;						// 8 bits of alpha
	for (size_t i = 0; i < px.size(); i += 4)
	{
		out[18 + i + 0] = px[i + 2];	// TGA's order is B, G, R, A
		out[18 + i + 1] = px[i + 1];
		out[18 + i + 2] = px[i + 0];
		out[18 + i + 3] = px[i + 3];
	}
	return out;
}

} // namespace ground_noise
