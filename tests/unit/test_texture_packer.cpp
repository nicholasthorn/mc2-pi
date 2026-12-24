// tests/unit/test_texture_packer.cpp: textures compressed on other threads come
// back whole, to the right owner and byte for byte as LZCompress makes them
// (mclib/texture_packer.h).

#include "doctest.h"

#include "lz.h"
#include "texture_packer.h"

#include <cstring>

namespace {

std::vector<uint8_t> pixels(size_t size, unsigned seed)
{
	std::vector<uint8_t> data(size);
	unsigned value = seed * 2654435761u + 1;
	for (size_t i = 0; i < size; i++) {
		value = value * 1103515245u + 12345u;
		data[i] = static_cast<uint8_t>((i % 7 < 4) ? seed : value >> 16);	// partly compressible
	}
	return data;
}

TexturePacker::Id add(TexturePacker& packer, const std::vector<uint8_t>& data)
{
	auto raw = std::make_unique<uint8_t[]>(data.size());
	memcpy(raw.get(), data.data(), data.size());
	return packer.add(std::move(raw), data.size());
}

void checkPacked(const TexturePacker::Packed& packed, std::vector<uint8_t> data)
{
	std::vector<uint8_t> expected(data.size() * 2 + 64);
	expected.resize(LZCompress(expected.data(), data.data(), data.size(), LZ_COMPRESS_FAST));
	REQUIRE(packed.data);
	REQUIRE(packed.size == expected.size());
	CHECK(memcmp(packed.data.get(), expected.data(), expected.size()) == 0);
}

} // namespace

TEST_SUITE("TexturePacker")
{

TEST_CASE("the bytes are LZCompress's, whatever the threads and the order they are taken in")
{
	for (const unsigned threads : { 0u, 1u, 4u }) {
		CAPTURE(threads);
		TexturePacker packer(threads);
		std::vector<std::vector<uint8_t>> all;
		std::vector<TexturePacker::Id> ids;
		for (unsigned i = 0; i < 40; i++) {
			all.push_back(pixels(1 + i * 1777, i));
			ids.push_back(add(packer, all.back()));
			CHECK(ids.back() != 0);
		}
		for (size_t i = 0; i < all.size(); i++) {
			const size_t which = (i * 27) % all.size();
			checkPacked(packer.take(ids[which]), all[which]);
		}
	}
}

TEST_CASE("over the limit, add() helps and nothing is lost")
{
	TexturePacker packer(2, 100000);
	std::vector<TexturePacker::Id> ids;
	for (unsigned i = 0; i < 30; i++)
		ids.push_back(add(packer, pixels(65536, i)));
	for (unsigned i = 0; i < 30; i++)
		checkPacked(packer.take(ids[i]), pixels(65536, i));
}

TEST_CASE("a dropped texture is gone, and the others are not")
{
	TexturePacker packer(2);
	std::vector<TexturePacker::Id> ids;
	for (unsigned i = 0; i < 30; i++)
		ids.push_back(add(packer, pixels(40000, i)));
	for (unsigned i = 0; i < 30; i += 2)
		packer.drop(ids[i]);
	for (unsigned i = 1; i < 30; i += 2)
		checkPacked(packer.take(ids[i]), pixels(40000, i));
	CHECK(!packer.take(ids[0]).data);
	CHECK(!packer.take(ids[1]).data);	// taken once already
	CHECK(!packer.take(0).data);
	packer.drop(0);
}

TEST_CASE("closing with work left does not hang")
{
	TexturePacker packer(3);
	for (unsigned i = 0; i < 50; i++)
		add(packer, pixels(100000, i));
}

}
