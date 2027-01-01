// tests/unit/test_fit_name.cpp: code/fit_name.h
#include "doctest.h"

#include "fit_name.h"

#include <cstring>
#include <string>

TEST_CASE("only a last .fit is taken off a name, in any case")
{
	const char* const cases[][2] = { { "mc2_01.fit", "mc2_01" }, { "MAP_01.FIT", "MAP_01" }, { "a.Fit", "a" },
		{ "my.fit.fit", "my.fit" }, { "my.fitted", "my.fitted" }, { "a.fit.bak", "a.fit.bak" }, { "fit", "fit" },
		{ ".fit", "" }, { "", "" } };
	for (const auto& [given, wanted] : cases)
	{
		CAPTURE(given);
		char name[32];
		std::strcpy(name, given);
		mc2::dropFitExtension(name);
		CHECK(std::string(name) == wanted);
	}
}
