// tests/unit/test_filecount.cpp: mclib/filecount.h
#include "doctest.h"

#include "filecount.h"

TEST_CASE("a count from a file is kept within its table")
{
	CHECK(mc2::fileCount(6000L, 0, 65536, "textures.fit", "MaxTerrainTextures") == 6000);
	CHECK(mc2::fileCount(0L, 0, 10, "a.fit", "Count") == 0);
	CHECK(mc2::fileCount(10L, 0, 10, "a.fit", "Count") == 10);
	CHECK(mc2::fileCount(-1L, 0, 10, "a.fit", "Count") == 0);
	CHECK(mc2::fileCount(0L, 1, 10, "a.fit", "Count") == 1);
	CHECK(mc2::fileCount(2147483647L, 0, 10, "a.fit", "Count") == 10);
	CHECK(mc2::fileCount(4294967295UL, 0, 256, "a.fit", "Count") == 256);
}
