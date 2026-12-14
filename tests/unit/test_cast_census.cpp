// tests/unit/test_cast_census.cpp
//
// Casts that read one type's bytes as another keep their old results once
// written portably: MString's hash and Stuff's float-to-WORD truncation.
//
// Ported from mc2-vulkan-remastered tests/unit/test_cast_census.cpp
// (c5bc87466, fixes 248e1ac7e and 7b05b88cc). Their third case,
// double2long, tests a function that is file-local in ablxstd.cpp and
// ablmc2_internal.h here; it already reads the double's bytes with memcpy.

#include "doctest.h"

#include "stuff/stuff.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace
{

// The 2001 hash over a NUL-terminated buffer padded to whole words, so its
// whole-word reads stay inside the buffer. The shift count is masked to
// five bits, as the x86 and x64 shift instructions do.
long legacyHash (const std::string &text)
{
	// built from the text, then padded: GCC 12 and 13 take a memcpy of
	// text.size() into a vector of text.size() + 8 for an overflow
	// (-Wstringop-overflow, the GCC CI jobs and bookworm)
	std::vector<char> padded(text.begin(), text.end());
	padded.resize(text.size() + 8, 0);
	static const int andAway[3] = {0x000000ff, 0x0000ffff, 0x00ffffff};
	const int length = static_cast<int>(text.size());
	unsigned ret = 0;
	int i, r, len = length >> 2;
	for (i = 0; i < len; i++)
	{
		std::memcpy(&r, padded.data() + 4 * i, sizeof(r));
		r = r >> (i & 31);
		ret += static_cast<unsigned>(r);
	}
	int word;
	std::memcpy(&word, padded.data() + 4 * i, sizeof(word));
	ret += (length & 0x3) ? static_cast<unsigned>(word & andAway[(length & 0x3) - 1]) : 0u;
	return static_cast<long>(ret & 0x7fffffff);
}

} // namespace

TEST_SUITE("CastCensus")
{

// A string of 128 characters or more shifted an int by 32 or more (undefined,
// and UBSan stops on it), and the tail read a whole word past short text.
TEST_CASE("MString hash equals the legacy formula for lengths 0 to 200")
{
	std::string text;
	for (int length = 0; length <= 200; ++length)
	{
		Stuff::MString value(text.c_str());
		CHECK_MESSAGE(static_cast<long>(value.GetHashValue()) == legacyHash(text), "length " << length);
		text += static_cast<char>(0x21 + (length * 37) % 94);
		if (length % 7 == 3)
			text.back() = static_cast<char>(0xC3);	// a high byte: sign-extends in the shift
	}
}

TEST_CASE("float to WORD truncation keeps the legacy round half to even")
{
	int wrong = 0;
	for (unsigned n = 0; n < 65536; ++n)
	{
		if (Stuff::Truncate_Float_To_Word(static_cast<float>(n)) != (n & ~1u))
			++wrong;
		for (float fraction : {0.25f, 0.5f, 0.75f})
			if (Stuff::Truncate_Float_To_Word(static_cast<float>(n) + fraction) != n)
				++wrong;
	}
	CHECK(wrong == 0);
}

} // TEST_SUITE("CastCensus")
