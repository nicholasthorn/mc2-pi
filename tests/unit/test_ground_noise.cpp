// ground_noise.h: the terrain detail shader's tiling noise texture
// (GROUND-DETAIL.md, layer b).

#include "doctest.h"

#include "mclib/ground_noise.h"

#include <cmath>
#include <cstdlib>

using namespace ground_noise;

TEST_SUITE("GroundNoise")
{
TEST_CASE("tileNoise tiles: the texel past the last is the first")
{
	for (int cells : {6, 8, 16})
		for (int i = 0; i < SIZE; i += 7)
		{
			// one texel past the right edge continues smoothly into texel 0
			const float last = tileNoise(SIZE - 1, i, cells, 5u);
			const float wrapped = tileNoise(0, i, cells, 5u);
			const float step = std::fabs(tileNoise(SIZE - 2, i, cells, 5u) - last);
			CHECK(std::fabs(last - wrapped) <= step + 0.1f);
			CHECK(std::fabs(tileNoise(i, SIZE - 1, cells, 5u) - tileNoise(i, 0, cells, 5u)) < 0.15f);
		}
}

TEST_CASE("tileNoise is in 0..1 and on the lattice it is the lattice's value")
{
	for (int y = 0; y < SIZE; y += 3)
		for (int x = 0; x < SIZE; x += 3)
		{
			const float v = tileNoise(x, y, 16, 9u);
			CHECK(v >= 0.0f);
			CHECK(v <= 1.0f);
		}
	CHECK(tileNoise(0, 0, 16, 9u) == doctest::Approx(static_cast<float>(ground_scatter::cellHash(0, 0, 9u) & 0xffffu) / 65535.0f));
}

TEST_CASE("the image: the same every time, every channel spread over most of its range")
{
	const std::vector<uint8_t> a = image();
	REQUIRE(a.size() == static_cast<size_t>(SIZE) * SIZE * 4);
	CHECK(a == image());
	for (int ch = 0; ch < 4; ++ch)
	{
		int lo = 255, hi = 0;
		for (size_t i = static_cast<size_t>(ch); i < a.size(); i += 4)
		{
			lo = std::min(lo, static_cast<int>(a[i]));
			hi = std::max(hi, static_cast<int>(a[i]));
		}
		CHECK(hi - lo > 150);
	}
}

TEST_CASE("the image's neighbours differ little: smooth, no hash speckle")
{
	const std::vector<uint8_t> a = image();
	for (int ch = 0; ch < 4; ++ch)
	{
		int worst = 0;
		for (int y = 0; y < SIZE; ++y)
			for (int x = 0; x < SIZE - 1; ++x)
			{
				const size_t i = (static_cast<size_t>(y) * SIZE + x) * 4 + ch;
				worst = std::max(worst, std::abs(static_cast<int>(a[i]) - static_cast<int>(a[i + 4])));
			}
		// the finest octaves have cells of 4 texels and the contrast doubles
		// them, so a step of about 60 is smooth noise; a hash per texel
		// (speckle) steps by up to 255
		CHECK(worst < 96);
	}
}

TEST_CASE("the TGA: an 18-byte header for 256 x 256 at 32 bits, then B, G, R, A")
{
	const std::vector<uint8_t> t = tga();
	const std::vector<uint8_t> px = image();
	REQUIRE(t.size() == 18 + px.size());
	CHECK(t[2] == 2);
	CHECK((t[12] | (t[13] << 8)) == SIZE);
	CHECK((t[14] | (t[15] << 8)) == SIZE);
	CHECK(t[16] == 32);
	CHECK(t[18 + 0] == px[2]);
	CHECK(t[18 + 1] == px[1]);
	CHECK(t[18 + 2] == px[0]);
	CHECK(t[18 + 3] == px[3]);
}
}
