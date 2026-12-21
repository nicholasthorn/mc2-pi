// tests/unit/test_msl_text.cpp
//
// mclib/msl_text.h: the ASE parser's GetNextLine stops at the terminator and
// never writes past its line buffer.

#include "doctest.h"

#include "msl_text.h"

#include <string>

TEST_SUITE("MslText")
{

TEST_CASE("the line after the first newline is returned")
{
	char out[64];
	mslNextLineAfterFirstNewline("*NODE_NAME \"x\"\n*NODE_PARENT \"y\"\n*TM", out, sizeof(out));
	CHECK(std::string(out) == "*NODE_PARENT \"y\"");
}

TEST_CASE("the last line, with no newline after it, is returned whole")
{
	char out[64];
	mslNextLineAfterFirstNewline("head\ntail", out, sizeof(out));
	CHECK(std::string(out) == "tail");
}

TEST_CASE("no newline gives an empty line")
{
	char out[8] = "junk";
	mslNextLineAfterFirstNewline("no newline here", out, sizeof(out));
	CHECK(out[0] == 0);
}

TEST_CASE("a long line is cut to the buffer")
{
	char out[8];
	out[7] = 'X';
	mslNextLineAfterFirstNewline("a\n0123456789abcdef\n", out, 6);
	CHECK(std::string(out) == "01234");
	CHECK(out[7] == 'X');		// nothing written past the size given
}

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
