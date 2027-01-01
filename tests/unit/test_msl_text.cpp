// tests/unit/test_msl_text.cpp
//
// mclib/msl_text.h: an animation's frame numbers stay inside its tracks.

#include "doctest.h"

#include "msl_text.h"

TEST_SUITE("MslText")
{

TEST_CASE("an animation frame number is clamped to its track")
{
	// valid frames pass through
	CHECK(mslClampFrameIndex(0, 10) == 0);
	CHECK(mslClampFrameIndex(9, 10) == 9);
	// past the end: the last frame (the old code read past quat[] and pos[])
	CHECK(mslClampFrameIndex(10, 10) == 9);
	CHECK(mslClampFrameIndex(500, 10) == 9);
	// before the start, and a track with no frames
	CHECK(mslClampFrameIndex(-1, 10) == 0);
	CHECK(mslClampFrameIndex(3, 0) == 0);
}

} // TEST_SUITE("MslText")
