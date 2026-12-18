// tests/unit/test_ktx2.cpp: the KTX2 texture reader and its decoder
// (GameOS/gameos/utils/ktx2.h).

#include "doctest.h"

#include "utils/ktx2.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace
{

using Bytes = std::vector<uint8_t>;

void put(Bytes& out, uint64_t value, int bytes)
{
	for (int i = 0; i < bytes; i++)
		out.push_back((uint8_t)(value >> (8 * i)));
}

struct FileSpec
{
	uint32_t vkFormat = 37;
	uint32_t typeSize = 1;
	uint32_t width = 2;
	uint32_t height = 2;
	uint32_t depth = 0;
	uint32_t layers = 0;
	uint32_t faces = 1;
	uint32_t levelField = 1;
	uint32_t supercompression = 0;
	std::vector<Bytes> levels = { Bytes(16, 7) };
	std::string keyValues;      // the key/value data, after the levels
};

Bytes build(const FileSpec& spec)
{
	Bytes out = { 0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n' };
	for (const uint32_t v : { spec.vkFormat, spec.typeSize, spec.width, spec.height, spec.depth, spec.layers,
			spec.faces, spec.levelField, spec.supercompression })
		put(out, v, 4);
	out.resize(80, 0);
	uint64_t offset = 80 + 24 * spec.levels.size();
	for (const Bytes& level : spec.levels)
	{
		put(out, offset, 8);
		put(out, level.size(), 8);
		put(out, level.size(), 8);
		offset += level.size();
	}
	for (const Bytes& level : spec.levels)
		out.insert(out.end(), level.begin(), level.end());
	if (!spec.keyValues.empty())
	{
		Bytes place;
		put(place, out.size(), 4);
		put(place, spec.keyValues.size(), 4);
		std::copy(place.begin(), place.end(), out.begin() + 56);
		out.insert(out.end(), spec.keyValues.begin(), spec.keyValues.end());
	}
	return out;
}

void set64(Bytes& file, size_t at, uint64_t value)
{
	for (int i = 0; i < 8; i++)
		file[at + i] = (uint8_t)(value >> (8 * i));
}

// "" when the file reads, else why not
std::string reason(const Bytes& file)
{
	std::string error;
	const std::optional<ktx2::Texture> texture = ktx2::parse(file, error);
	CHECK(texture.has_value() == error.empty());
	if (texture)
		CHECK_FALSE(texture->levels.empty());
	return error;
}

// a file that must read; the levels point into it
ktx2::Texture parsed(const Bytes& file)
{
	std::string error;
	const std::optional<ktx2::Texture> texture = ktx2::parse(file, error);
	REQUIRE_MESSAGE(texture.has_value(), error);
	return *texture;
}

// a block decoded on its own, as 16 RGBA pixels
Bytes decodeBlock(uint32_t vkFormat, const Bytes& block)
{
	FileSpec spec;
	spec.vkFormat = vkFormat;
	spec.width = spec.height = 4;
	spec.levels = { block };
	const Bytes file = build(spec);
	const ktx2::Texture texture = parsed(file);
	const std::optional<Bytes> rgba = ktx2::decode(texture.format, texture.levels[0]);
	REQUIRE(rgba);
	REQUIRE(rgba->size() == 64);
	return *rgba;
}

std::array<int, 4> pixel(const Bytes& rgba, size_t index)
{
	return { rgba[index * 4], rgba[index * 4 + 1], rgba[index * 4 + 2], rgba[index * 4 + 3] };
}

} // namespace

TEST_SUITE("Ktx2")
{

TEST_CASE("a level's bytes, for each format")
{
	struct Expected { uint32_t vk; ktx2::Codec codec; size_t bytes; bool alpha; bool decodes; };
	// 13x7: no side a whole number of blocks
	const Expected formats[] = {
		{ 37, ktx2::Codec::Rgba8, 13 * 7 * 4, true, true },
		{ 43, ktx2::Codec::Rgba8, 13 * 7 * 4, true, true },
		{ 131, ktx2::Codec::Bc1Rgb, 4 * 2 * 8, false, true },
		{ 134, ktx2::Codec::Bc1Rgba, 4 * 2 * 8, true, true },
		{ 137, ktx2::Codec::Bc3, 4 * 2 * 16, true, true },
		{ 145, ktx2::Codec::Bc7, 4 * 2 * 16, true, true },
		{ 146, ktx2::Codec::Bc7, 4 * 2 * 16, true, true },
		{ 147, ktx2::Codec::Etc2Rgb8, 4 * 2 * 8, false, false },
		{ 150, ktx2::Codec::Etc2Rgb8A1, 4 * 2 * 8, true, false },
		{ 151, ktx2::Codec::Etc2Rgba8, 4 * 2 * 16, true, false },
		{ 157, ktx2::Codec::Astc, 4 * 2 * 16, true, false },       // 4x4
		{ 163, ktx2::Codec::Astc, 3 * 2 * 16, true, false },       // 6x5
		{ 184, ktx2::Codec::Astc, 2 * 1 * 16, true, false },       // 12x12
	};
	for (const Expected& e : formats)
	{
		CAPTURE(e.vk);
		FileSpec spec;
		spec.vkFormat = e.vk;
		spec.width = 13;
		spec.height = 7;
		spec.levels = { Bytes(e.bytes, 0) };
		const Bytes file = build(spec);
		const ktx2::Texture texture = parsed(file);
		CHECK(texture.format.codec == e.codec);
		CHECK(texture.format.hasAlpha() == e.alpha);
		CHECK(texture.format.astcSize == (e.codec == ktx2::Codec::Astc ? (e.vk - 157) / 2 : 0u));
		CHECK(ktx2::canDecode(texture.format) == e.decodes);
		const std::optional<Bytes> rgba = ktx2::decode(texture.format, texture.levels[0]);
		CHECK(rgba.has_value() == e.decodes);
		if (rgba)
			CHECK(rgba->size() == 13u * 7u * 4u);

		spec.levels[0].push_back(0);
		CHECK(reason(build(spec)) == "level 0 has the wrong length");
	}
}

TEST_CASE("a mip chain, and a part of one")
{
	FileSpec spec;
	spec.width = 4;
	spec.height = 1;
	spec.levelField = 3;
	spec.levels = { Bytes(16, 1), Bytes(8, 2), Bytes(4, 3) };
	const Bytes file = build(spec);
	const ktx2::Texture texture = parsed(file);
	REQUIRE(texture.levels.size() == 3);
	CHECK(texture.levels[1].width == 2);
	CHECK(texture.levels[1].height == 1);
	CHECK(texture.levels[2].data[0] == 3);

	spec.levelField = 2;
	spec.levels.pop_back();
	CHECK(reason(build(spec)) == "");

	// 0: one level, the rest to be made by the reader
	spec.levelField = 0;
	spec.levels.pop_back();
	CHECK(reason(build(spec)) == "");

	spec.levelField = 4;
	spec.levels = { Bytes(16, 1), Bytes(8, 2), Bytes(4, 3), Bytes(4, 4) };
	CHECK(reason(build(spec)) == "4 levels, more than the size has");
	spec.levelField = 0xffffffffu;
	CHECK(reason(build(spec)) != "");
}

TEST_CASE("files of a kind the game has no use for say so")
{
	const auto with = [](auto change) {
		FileSpec spec;
		change(spec);
		return reason(build(spec));
	};
	CHECK(with([](FileSpec&) {}) == "");
	// format 0 is Basis Universal, which needs a data format descriptor
	CHECK(with([](FileSpec& s) { s.vkFormat = 0; }).find("data format descriptor") != std::string::npos);
	CHECK(with([](FileSpec& s) { s.vkFormat = 141; }).find("BC5") != std::string::npos);
	CHECK(with([](FileSpec& s) { s.vkFormat = 143; }).find("BC6H") != std::string::npos);
	CHECK(with([](FileSpec& s) { s.vkFormat = 23; }) == "Vulkan format 23 is not supported");
	CHECK(with([](FileSpec& s) { s.vkFormat = 185; }) != "");
	CHECK(with([](FileSpec& s) { s.supercompression = 2; }).find("supercompression 2") == 0);
	CHECK(with([](FileSpec& s) { s.typeSize = 4; }) != "");
	CHECK(with([](FileSpec& s) { s.depth = 1; }) != "");
	CHECK(with([](FileSpec& s) { s.layers = 1; }) != "");
	CHECK(with([](FileSpec& s) { s.faces = 6; }) != "");
	CHECK(with([](FileSpec& s) { s.width = 0; }) != "");
	CHECK(with([](FileSpec& s) { s.height = 0xffffffffu; }) != "");
	CHECK(with([](FileSpec& s) { s.width = ktx2::kMaxSide + 1; }) != "");
}

TEST_CASE("a file stored bottom row first is turned down")
{
	const auto with = [](const std::string& keyValues) {
		FileSpec spec;
		spec.keyValues = keyValues;
		return build(spec);
	};
	const std::string writer("\x0c\0\0\0KTXwriter\0me\0\0\0\0", 20);
	CHECK(reason(with(writer)) == "");
	CHECK(reason(with(writer + std::string("\x12\0\0\0KTXorientation\0rd\0\0\0", 24))) == "");
	const std::string up = "the bottom row is first: cook it with the top row first";
	CHECK(reason(with(writer + std::string("\x12\0\0\0KTXorientation\0ru\0\0\0", 24))) == up);
	CHECK(reason(with(std::string("KTXorientation\0", 15))) == up);        // cut before its value

	Bytes file = with(writer);
	file[60] = 21;                                  // one byte past the end
	CHECK(reason(file) == "the key/value data is outside the file");
	file = with(writer);
	file[59] = 0xff;
	CHECK(reason(file) == "the key/value data is outside the file");
}

TEST_CASE("a damaged file is turned down, not read past")
{
	FileSpec spec;
	spec.levelField = 2;
	spec.levels = { Bytes(16, 1), Bytes(4, 2) };
	const Bytes good = build(spec);
	REQUIRE(reason(good) == "");
	for (size_t size = 0; size < good.size(); size++)
	{
		CAPTURE(size);
		CHECK(reason(Bytes(good.begin(), good.begin() + (long)size)) != "");
	}

	const size_t first = 80, second = 80 + 24;
	Bytes file = good;
	set64(file, first, UINT64_MAX - 15);            // wraps when its length is added
	CHECK(reason(file) == "level 0 is outside the file");
	file = good;
	set64(file, first, 0);                          // the header as pixels
	CHECK(reason(file) == "level 0 is outside the file");
	file = good;
	set64(file, second, 80 + 48 + 12);              // the end of level 0
	CHECK(reason(file) == "level 1 overlaps another level");
	file = good;
	set64(file, first + 16, 32);                    // unpacks to more than it stores
	CHECK(reason(file) == "level 0 has the wrong length");
	file = good;
	file[0] = 0;
	CHECK(reason(file) == "not a KTX2 file");
}

TEST_CASE("BC1 decodes to its four colours, its clear black only with alpha")
{
	// red over blue: four colours, selected in turn along each row
	const Bytes opaque = { 0x00, 0xF8, 0x1F, 0x00, 0xE4, 0xE4, 0xE4, 0xE4 };
	const Bytes four = decodeBlock(131, opaque);
	CHECK(pixel(four, 0) == std::array<int, 4>{ 255, 0, 0, 255 });
	CHECK(pixel(four, 1) == std::array<int, 4>{ 0, 0, 255, 255 });
	CHECK(pixel(four, 2) == std::array<int, 4>{ 170, 0, 85, 255 });
	CHECK(pixel(four, 3) == std::array<int, 4>{ 85, 0, 170, 255 });

	// blue over red: three colours, and the fourth is black
	const Bytes keyed = { 0x1F, 0x00, 0x00, 0xF8, 0xFF, 0xFF, 0xFF, 0xFF };
	CHECK(pixel(decodeBlock(133, keyed), 0) == std::array<int, 4>{ 0, 0, 0, 0 });
	CHECK(pixel(decodeBlock(131, keyed), 0) == std::array<int, 4>{ 0, 0, 0, 255 });
}

TEST_CASE("BC3 and BC7 decode colour and alpha")
{
	// alpha 200 and 100, the first for every pixel; red
	const Bytes bc3 = { 200, 100, 0, 0, 0, 0, 0, 0, 0x00, 0xF8, 0x1F, 0x00, 0, 0, 0, 0 };
	CHECK(pixel(decodeBlock(137, bc3), 15) == std::array<int, 4>{ 255, 0, 0, 200 });

	// mode 6, both ends 200, 100, 50, 254: 7 bits a channel, shared low bit 0
	std::array<uint64_t, 2> bits = { 1u << 6, 0 };
	int at = 7;
	for (const uint64_t channel : { 100, 100, 50, 50, 25, 25, 127, 127 })
	{
		for (int b = 0; b < 7; b++, at++)
			bits[(size_t)at / 64] |= ((channel >> b) & 1) << (at % 64);
	}
	Bytes bc7;
	put(bc7, bits[0], 8);
	put(bc7, bits[1], 8);
	CHECK(pixel(decodeBlock(145, bc7), 0) == std::array<int, 4>{ 200, 100, 50, 254 });
	CHECK(pixel(decodeBlock(146, bc7), 15) == std::array<int, 4>{ 200, 100, 50, 254 });
}

TEST_CASE("a level smaller than its blocks keeps the pixels in place")
{
	// 5x3: two blocks, red then blue; the second fills one column
	FileSpec spec;
	spec.vkFormat = 131;
	spec.width = 5;
	spec.height = 3;
	spec.levels = { { 0x00, 0xF8, 0, 0, 0, 0, 0, 0, 0x1F, 0x00, 0, 0, 0, 0, 0, 0 } };
	const Bytes file = build(spec);
	const ktx2::Texture texture = parsed(file);
	const std::optional<Bytes> rgba = ktx2::decode(texture.format, texture.levels[0]);
	REQUIRE(rgba);
	REQUIRE(rgba->size() == 5 * 3 * 4);
	for (size_t i = 0; i < 15; i++)
	{
		CAPTURE(i);
		CHECK(pixel(*rgba, i) == (i % 5 == 4 ? std::array<int, 4>{ 0, 0, 255, 255 }
			: std::array<int, 4>{ 255, 0, 0, 255 }));
	}
}

} // TEST_SUITE("Ktx2")
