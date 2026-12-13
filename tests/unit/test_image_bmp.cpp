// tests/unit/test_image_bmp.cpp
//
// Image::loadBMP refuses a header whose width or height is 0 or past 65536
// (including the top-down and negative sizes BMP stores as large unsigned
// numbers), or past 2^26 pixels, instead of sizing its buffers and row loops
// from them.
//
// Ported from mc2-vulkan-remastered tests/unit/test_texture_decode.cpp
// "Image::loadBMP rejects degenerate dimensions instead of running off the
// buffer" (c5bc87466, fix c627aab81). A width of 0 looped the 8-bit palette
// expansion for ever; a huge one overflowed width * height * 3.

#include "doctest.h"

#include "utils/Image.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{

// A BMP with a 54-byte header and `payload` bytes of pixel data. Written to
// a scratch file in the working directory (the build tree); loadBMP closes it.
bool loadCraftedBmp (Image &img, uint32_t w, uint32_t h, uint16_t bpp, size_t payload)
{
	std::vector<uint8_t> f(54 + payload, 0);
	f[0] = 'B';
	f[1] = 'M';
	const uint32_t off = 54, bi = 40;
	std::memcpy(&f[10], &off, 4);
	std::memcpy(&f[14], &bi, 4);
	std::memcpy(&f[18], &w, 4);
	std::memcpy(&f[22], &h, 4);
	const uint16_t planes = 1;
	std::memcpy(&f[26], &planes, 2);
	std::memcpy(&f[28], &bpp, 2);

	const char *path = "bmp_scratch.bmp";
	FILE *out = fopen(path, "wb");
	REQUIRE(out != nullptr);
	REQUIRE(fwrite(f.data(), 1, f.size(), out) == f.size());
	fclose(out);
	FILE *in = fopen(path, "rb");
	REQUIRE(in != nullptr);
	const bool loaded = img.loadBMP(in);
	remove(path);
	return loaded;
}

} // namespace

TEST_SUITE("ImageBmp")
{

TEST_CASE("Image::loadBMP rejects degenerate dimensions instead of running off the buffer")
{
	for (const uint16_t bpp : {8, 24, 32})
	{
		CAPTURE(bpp);
		Image a;
		CHECK_FALSE(loadCraftedBmp(a, 0, 4, bpp, 4096));
		Image b;
		CHECK_FALSE(loadCraftedBmp(b, 4, 0, bpp, 4096));
		Image c;
		CHECK_FALSE(loadCraftedBmp(c, 0xFFFFFFFFu, 4, bpp, 4096));	// a negative width
		Image d;
		CHECK_FALSE(loadCraftedBmp(d, 4, 0xFFFFFFFCu, bpp, 4096));	// a top-down height
		Image e;
		// width * height * 3 wraps a 32-bit long (MSVC) and is 4.8 GB on 64-bit
		CHECK_FALSE(loadCraftedBmp(e, 40000, 40000, bpp, 4096));
	}
	Image ok;
	CHECK(loadCraftedBmp(ok, 2, 2, 24, 2 * 2 * 3));
	CHECK(ok.getWidth() == 2);
	CHECK(ok.getHeight() == 2);
}

} // TEST_SUITE("ImageBmp")
