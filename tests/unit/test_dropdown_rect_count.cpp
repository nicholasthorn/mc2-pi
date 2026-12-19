// tests/unit/test_dropdown_rect_count.cpp
//
// gui/rect_count_clamp.h: a drop list's or combo box's Rectcount from a FIT
// file never sizes rects[] below the three the widgets index, nor above what
// fits the child list.

#include "doctest.h"

#include "rect_count_clamp.h"

TEST_SUITE("DropdownRectCount")
{

TEST_CASE("stock counts are kept")
{
	CHECK(clampDropdownRectCount(3) == 3);
	CHECK(clampDropdownRectCount(5) == 5);
	CHECK(dropdownRectAllocCount(3) == 3);
	CHECK(dropdownRectAllocCount(5) == 5);
}

TEST_CASE("a damaged count is clamped, and three rects always exist")
{
	CHECK(clampDropdownRectCount(-4) == 0);
	CHECK(clampDropdownRectCount(1000000) == DROPDOWN_MAX_RECTS);
	CHECK(dropdownRectAllocCount(0) == 3);
	CHECK(dropdownRectAllocCount(1) == 3);
	CHECK(dropdownRectAllocCount(clampDropdownRectCount(1000000)) == DROPDOWN_MAX_RECTS);
}

} // TEST_SUITE("DropdownRectCount")
