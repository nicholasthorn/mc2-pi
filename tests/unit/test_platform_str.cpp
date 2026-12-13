// tests/unit/test_platform_str.cpp
//
// S_strcmp and S_strncmp (GameOS/src/platform_str.cpp) order strings as
// strcmp does: negative, zero or positive, comparing unsigned bytes.
//
// Ported from mc2-vulkan-remastered tests/unit/test_platform_portability.cpp
// "platform/S_strcmp and S_strncmp order both ways" (c5bc87466, fix
// 778d8d291). They returned 0 ("equal") for every s1 < s2 and -1 for
// s1 > s2. Nothing calls them here yet, so no behaviour changes.

#include "doctest.h"

#include "platform_str.h"

TEST_SUITE("PlatformStr")
{

TEST_CASE("S_strcmp and S_strncmp order both ways")
{
	CHECK(S_strncmp("Fusion Engine", "vehicle", 7) != 0);	// 'F' < 'v' compared equal
	CHECK(S_strncmp("1", "vehicle", 7) < 0);
	CHECK(S_strncmp("zeta", "vehicle", 7) > 0);
	CHECK(S_strncmp("vehicle sensors", "vehicle", 7) == 0);
	CHECK(S_strcmp("abc", "abd") < 0);
	CHECK(S_strcmp("abd", "abc") > 0);
	CHECK(S_strcmp("abc", "abc") == 0);
	CHECK(S_strcmp("abc", "abcd") < 0);		// a strict prefix
	CHECK(S_strcmp("abcd", "abc") > 0);
	CHECK(S_strcmp("", "a") < 0);
	CHECK(S_strncmp("veh", "vehicle", 7) < 0);	// a prefix shorter than n
	CHECK(S_strncmp("", "vehicle", 7) < 0);
	CHECK(S_strncmp("vehicle", "veh", 7) > 0);
	CHECK(S_strncmp("zzz", "aaa", 0) == 0);		// n == 0 compares nothing
	CHECK(S_strncmp("vehicle", "vehicle", 100) == 0);	// n past both strings
	CHECK(S_strncmp("abc", "abd", 100) < 0);
	CHECK(S_strncmp("Vehicle", "vehicle", 7) < 0);	// case sensitive ('V' < 'v')
	CHECK(S_strncmp("vehicle", "Vehicle", 7) > 0);
	CHECK(S_strcmp("\xe9", "a") > 0);			// unsigned bytes
}

} // TEST_SUITE("PlatformStr")
