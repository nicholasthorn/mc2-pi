// tests/unit/test_abl_concat.cpp
//
// ABL's concat() appends with appendBounded (GameOS/gameos/utils/str_bounded):
// it stops at the variable's last byte and keeps the NUL inside it.
//
// Ported from mc2-vulkan-remastered tests/unit/test_abl_concat.cpp
// (c5bc87466), the cases test_str_bounded.cpp did not already cover. Ours
// returns nothing, so their dropped-character counts are left out. Their
// other cases differ on purpose or test a helper we do not have: an
// unterminated variable is left alone here (they terminate it), and a
// destination of unknown size is a different code path (ablxstd.cpp).

#include "doctest.h"

#include <cstring>
#include <utils/str_bounded.h>

TEST_SUITE("AblConcat")
{

TEST_CASE("an append that fills the variable exactly keeps it all; one more character is cut")
{
	char block[10];
	std::memset(block, 'X', sizeof(block));
	// "abcd" + "efg" is 7 characters and the NUL: exactly 8
	std::strcpy(block, "abcd");
	appendBounded(block, 8, "efg");
	CHECK(std::strcmp(block, "abcdefg") == 0);
	CHECK(block[8] == 'X');
	std::strcpy(block, "abcd");
	appendBounded(block, 8, "efgh");
	CHECK(std::strcmp(block, "abcdefg") == 0);
	CHECK(block[8] == 'X');
	CHECK(block[9] == 'X');
}

TEST_CASE("a one-byte variable holds only the NUL")
{
	char one[2] = {'\0', 'q'};
	appendBounded(one, 1, "zz");
	CHECK(one[0] == '\0');
	CHECK(one[1] == 'q');
}

TEST_CASE("an empty item appends nothing and keeps the text terminated")
{
	char s[8] = "ab";
	appendBounded(s, "");
	CHECK(std::strcmp(s, "ab") == 0);
}

TEST_CASE("concat of a variable to itself appends the variable to itself, cut at the capacity")
{
	// the builtin passes the destination's own text as the item
	char roomy[16] = "abc";
	appendBounded(roomy, roomy);
	CHECK(std::strcmp(roomy, "abcabc") == 0);
	char tight[5] = "abc";
	appendBounded(tight, tight);
	CHECK(std::strcmp(tight, "abca") == 0);
}

} // TEST_SUITE("AblConcat")
