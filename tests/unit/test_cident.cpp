// tests/unit/test_cident.cpp
//
// Ported from the Vulkan remaster (tests/unit/test_file_inifile.cpp, "short
// paths append a longer extension once", fix 3b8fa9ae4).
// FullPathFileName::init compared the name's tail with the extension without
// checking the name is that long, so "a" + ".fit" read before its buffer
// (ASan: heap-buffer-overflow).

#include "doctest.h"

#include "cident.h"

#include <cstring>

TEST_CASE("FullPathFileName appends an extension longer than the name once")
{
	FullPathFileName shortName("", "a", ".fit");
	FullPathFileName suffixed("", "a.fit", ".fit");
	FullPathFileName inDir("data/", "b", ".fit");
	CHECK(std::strcmp(shortName, "a.fit") == 0);
	CHECK(std::strcmp(suffixed, "a.fit") == 0);
	CHECK(std::strcmp(inDir, "data/b.fit") == 0);
}
