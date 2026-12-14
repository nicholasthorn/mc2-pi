// tests/unit/test_pilotname.cpp
//
// A pilot's name: DisplayName in its file when it has one, else its
// DescIndex string (the shim's resource strings are all empty).

#include "doctest.h"

#include "inifile.h"
#include "pilotname.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{

std::string nameFrom(const char* general, int outSize = 80)
{
	const char* path = "pilotname_scratch.fit";
	FILE* fp = fopen(path, "wb");
	REQUIRE(fp != nullptr);
	fprintf(fp, "FITini\r\n\r\n[General]\r\n%sl DescIndex = 42019\r\n\r\n[Skills]\r\nst DisplayName = \"Skills\"\r\nFITend\r\n", general);
	fclose(fp);
	FitIniFile file;
	REQUIRE(file.open(path) == NO_ERR);
	REQUIRE(file.seekBlock("General") == NO_ERR);
	char out[256];
	memset(out, 'x', sizeof(out));
	pilotDisplayName(file, 42019, out, outSize);
	file.close();
	remove(path);
	return std::string(out);
}

} // namespace

TEST_SUITE("PilotName") {

TEST_CASE("DisplayName names the pilot") {
	CHECK(nameFrom("st DisplayName = \"Adam Steiner\"\r\n") == "Adam Steiner");
}

TEST_CASE("without DisplayName the DescIndex string does, as in stock") {
	CHECK(nameFrom("st Name = \"Palerider\"\r\n") == "");
}

TEST_CASE("an empty DisplayName counts as none") {
	CHECK(nameFrom("st DisplayName = \"\"\r\n") == "");
}

TEST_CASE("a DisplayName too long for the buffer falls back to DescIndex") {
	CHECK(nameFrom("st DisplayName = \"Adam Steiner\"\r\n", 8) == "");
	CHECK(nameFrom("st DisplayName = \"Hawkins\"\r\n", 8) == "Hawkins");
}

} // TEST_SUITE
