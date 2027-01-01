// tests/unit/test_layoutsuffix.cpp
//
// code/layoutsuffix.h: the layout picked for a screen width. Ported from the
// Vulkan remaster (3b55fabd4): a screen wider than every layout got the 640 one.

#include "doctest.h"

#include "layoutsuffix.h"

#include <initializer_list>
#include <string>

TEST_CASE("layout suffix: a screen as wide as a layout gets that layout")
{
	for (int width : {640, 1024, 1280, 1600, 1920})
		CHECK(mc2::layoutSuffix(width) == "_" + std::to_string(width));
}

TEST_CASE("layout suffix: a width between two layouts gets the wider one")
{
	CHECK(std::string(mc2::layoutSuffix(320)) == "_640");
	CHECK(std::string(mc2::layoutSuffix(800)) == "_1024");
	CHECK(std::string(mc2::layoutSuffix(1366)) == "_1600");
	CHECK(std::string(mc2::layoutSuffix(1680)) == "_1920");
}

TEST_CASE("layout suffix: a screen wider than every layout gets the widest")
{
	for (int width : {1921, 2560, 3440, 3840})
	{
		CAPTURE(width);
		CHECK(std::string(mc2::layoutSuffix(width)) == "_1920");
	}
}
