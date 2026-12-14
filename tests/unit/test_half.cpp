// tests/unit/test_half.cpp
//
// half (GameOS/gameos/utils/vec.cpp): float <-> IEEE 754 binary16 conversion.
// Both directions read a float's bits as an integer. They used to do it
// through a union; they now use std::bit_cast. These cases pin the bits the
// union version produced, so the change (and any later one) cannot move them:
// named values, every one of the 65536 half patterns read back as a float,
// and a sweep of float patterns written as halves (hashed, so a single moved
// bit fails). One deliberate change: floats below 2^-25 now give a signed
// zero. The old code shifted by up to 113 bits there (undefined behaviour);
// on x86 some of them came out as nonzero halves.

#include "doctest.h"

#include "utils/vec.h"

#include <bit>
#include <cstdint>

namespace {

uint16_t halfBits(float f)
{
	return half(f).sh;
}

uint32_t floatBits(uint16_t h)
{
	half v;
	v.sh = h;
	return std::bit_cast<uint32_t>(static_cast<float>(v));
}

// FNV-1a, 32 bit
struct Fnv {
	uint32_t h = 2166136261u;
	void add(uint32_t v)
	{
		for (int i = 0; i < 4; ++i) {
			h ^= (v >> (8 * i)) & 0xFFu;
			h *= 16777619u;
		}
	}
};

} // namespace

TEST_SUITE("Half")
{

TEST_CASE("float to half: named values")
{
	CHECK(halfBits(0.0f) == 0x0000);
	CHECK(halfBits(-0.0f) == 0x8000);
	CHECK(halfBits(1.0f) == 0x3C00);
	CHECK(halfBits(-2.0f) == 0xC000);
	CHECK(halfBits(0.5f) == 0x3800);
	CHECK(halfBits(65504.0f) == 0x7BFF);                         // largest half
	CHECK(halfBits(1.0e6f) == 0x7C00);                           // overflow to infinity
	CHECK(halfBits(std::bit_cast<float>(0x7F800000u)) == 0x7C00); // +infinity
	CHECK(halfBits(std::bit_cast<float>(0xFF800000u)) == 0xFC00); // -infinity
	CHECK(halfBits(std::bit_cast<float>(0x7FC00000u)) == 0x7E00); // quiet NaN
	CHECK(halfBits(std::bit_cast<float>(0x33800000u)) == 0x0001); // 2^-24, smallest denormal
	CHECK(halfBits(std::bit_cast<float>(0x38800000u)) == 0x0400); // 2^-14, smallest normal
	CHECK(halfBits(std::bit_cast<float>(0x33000000u)) == 0x0001); // 2^-25 rounds half up
	CHECK(halfBits(std::bit_cast<float>(0x32800000u)) == 0x0000); // 2^-26 rounds to zero
	CHECK(halfBits(std::bit_cast<float>(0x28000000u)) == 0x0000); // 2^-47, too small
	CHECK(halfBits(std::bit_cast<float>(0xA8000000u)) == 0x8000); // -2^-47, signed zero
	CHECK(halfBits(std::bit_cast<float>(0x00000001u)) == 0x0000); // smallest float denormal
}

TEST_CASE("half to float: named values")
{
	CHECK(floatBits(0x0000) == 0x00000000u);
	CHECK(floatBits(0x8000) == 0x80000000u);
	CHECK(floatBits(0x3C00) == 0x3F800000u);
	CHECK(floatBits(0xC000) == 0xC0000000u);
	CHECK(floatBits(0x7BFF) == 0x477FE000u);
	CHECK(floatBits(0x7C00) == 0x7F800000u);
	CHECK(floatBits(0xFC00) == 0xFF800000u);
	CHECK(floatBits(0x7E00) == 0x7FC00000u);
	CHECK(floatBits(0x0001) == 0x33800000u);
	CHECK(floatBits(0x0400) == 0x38800000u);
}

TEST_CASE("every half reads back as the same float bits, and round-trips")
{
	Fnv hash;
	for (uint32_t h = 0; h <= 0xFFFFu; ++h) {
		const uint32_t f = floatBits(static_cast<uint16_t>(h));
		hash.add(f);
		CHECK(halfBits(std::bit_cast<float>(f)) == h);
	}
	CHECK(hash.h == 0x7baea365u);
}

TEST_CASE("a sweep of float bit patterns writes the same halves")
{
	Fnv hash;
	for (uint64_t f = 0; f <= 0xFFFFFFFFu; f += 0x10001u)
		hash.add(halfBits(std::bit_cast<float>(static_cast<uint32_t>(f))));
	CHECK(hash.h == 0x081f017au);
}

} // TEST_SUITE
