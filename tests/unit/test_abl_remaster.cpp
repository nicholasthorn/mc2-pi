// tests/unit/test_abl_remaster.cpp: ABL fixes ported from the Vulkan remaster
// (its commit at each test).

#include "doctest.h"

#include "abl.h"
#include "fuzz/fuzz_support.h"
#include "fuzz/fuzz_targets.h"

#include <climits>
#include <string>
#include <vector>

namespace
{

// The module's static integers after a run of its code. Fails the test when
// the script does not compile or its run ends in an error.
std::vector<long> run(const std::string& source, const std::vector<std::string>& names)
{
	std::vector<long> values;
	const long handle = ablTestCompile(source.c_str());
	CHECK(handle >= 0);
	if (handle < 0)
		return values;
	ABLModule m;
	CHECK(m.init(handle) == 0);
	CHECK(fuzzGuarded([&m] { m.execute(); }));
	for (const std::string& name : names)
		values.push_back(m.getStaticInteger(const_cast<char*>(name.c_str())));
	m.destroy();
	ablTestClose();
	return values;
}

} // namespace

TEST_SUITE("AblRemaster")
{

// dbb025a55: every one of these was true
TEST_CASE("char arrays are compared by what they hold")
{
	const std::string source =
		"module M : integer;\n"
		"\tvar\n"
		"\t\tstatic char[4] a;\n"
		"\t\tstatic char[4] b;\n"
		"\t\tstatic integer bits;\n"
		"\t\tstatic integer same;\n"
		"\t\tstatic integer full;\n"
		"function test : integer;\n"
		"\tvar\n"
		"\t\tinteger r;\n"
		"\tcode\n"
		"\t\tr = 0;\n"
		"\t\tif (a == b) then r = r + 1; endif;\n"
		"\t\tif (a <> b) then r = r + 2; endif;\n"
		"\t\tif (a < b) then r = r + 4; endif;\n"
		"\t\tif (a <= b) then r = r + 8; endif;\n"
		"\t\tif (a > b) then r = r + 16; endif;\n"
		"\t\tif (a >= b) then r = r + 32; endif;\n"
		"\t\treturn(r);\n"
		"endfunction;\n"
		"\tcode\n"
		"\t\ta = \"ab\";\n"
		"\t\tb = \"ac\";\n"
		"\t\tbits = test;\n"
		"\t\tb = \"ab\";\n"
		"\t\tsame = test;\n"
		"\t\ta[2] = \"c\";\n"		// filled to the last byte
		"\t\ta[3] = \"d\";\n"
		"\t\tb = a;\n"
		"\t\tb[3] = \"c\";\n"
		"\t\tfull = test;\n"
		"\t\treturn(0);\n"
		"endmodule.\n";
	CHECK(run(source, {"bits", "same", "full"}) == std::vector<long>{2 + 4 + 8, 1 + 8 + 32, 2 + 16 + 32});
}

// df9c1fbda: an empty literal was pushed as a character
TEST_CASE("an empty string is a string")
{
	const std::string source =
		"module M : integer;\n"
		"\tvar\n"
		"\t\tstatic char[8] text;\n"
		"\t\tstatic char[8] other;\n"
		"\t\tstatic integer empty;\n"
		"\tcode\n"
		"\t\ttext = \"word\";\n"
		"\t\tother = text;\n"
		"\t\ttext = \"\";\n"
		"\t\tif (text < other) then empty = 1; endif;\n"
		"\t\tother = \"\";\n"
		"\t\tif (text == other) then empty = empty + 2; endif;\n"
		"\t\treturn(0);\n"
		"endmodule.\n";
	CHECK(run(source, {"empty"}) == std::vector<long>{3});
}

// 4005728b1: x64 raised a divide error, which ended the game
TEST_CASE("the lowest integer divided by -1 wraps")
{
	const std::string source =
		"module M : integer;\n"
		"\tvar\n"
		"\t\tstatic integer lowest;\n"
		"\t\tstatic integer minusone;\n"
		"\t\tstatic integer quotient;\n"
		"\t\tstatic integer rest;\n"
		"\t\tstatic integer plain;\n"
		"\tcode\n"
		"\t\tlowest = -2147483647 - 1;\n"
		"\t\tminusone = -1;\n"
		"\t\tquotient = lowest / minusone;\n"
		"\t\trest = lowest mod minusone;\n"
		"\t\tplain = 7 / minusone;\n"
		"\t\treturn(0);\n"
		"endmodule.\n";
	CHECK(run(source, {"quotient", "rest", "plain"}) == std::vector<long>{INT_MIN, 0, -7});
}

// 7bb042518: a comment or a directive inside a string was taken for one
TEST_CASE("a string keeps its slashes and number signs")
{
	const std::string source =
		"module M : integer;\n"
		"\tvar\n"
		"\t\tstatic char[16] text;\n"
		"\t\tstatic char[16] built;\n"
		"\t\tstatic integer same;\n"
		"\tcode\n"
		"\t\ttext = \"a//b#c\";\n"
		"\t\tbuilt = \"123456\";\n"		// for its terminator: a static starts as whatever memory held
		"\t\tbuilt[0] = \"a\";\n"
		"\t\tbuilt[1] = \"/\";\n"
		"\t\tbuilt[2] = \"/\";\n"
		"\t\tbuilt[3] = \"b\";\n"
		"\t\tbuilt[4] = \"#\";\n"
		"\t\tbuilt[5] = \"c\";\n"
		"\t\tif (text == built) then same = 1; endif;\n"
		"\t\treturn(0);\n"
		"endmodule.\n";
	CHECK(run(source, {"same"}) == std::vector<long>{1});
}

// 6f5063b82: getstatehandle lowered the script's own variable in place, and read a
// current state machine a module does not have
TEST_CASE("getstatehandle leaves the name it is given alone")
{
	const std::string source =
		"fsm M;\n"
		"\tvar\n"
		"\t\tstatic char[16] name;\n"
		"\t\tstatic char[16] before;\n"
		"\t\tstatic integer found;\n"
		"\t\tstatic integer same;\n"
		"state other;\n"
		"\tcode\n"
		"\t\tfound = 0;\n"
		"endstate;\n"
		"state START;\n"
		"\tcode\n"
		"\t\tname = \"OTHER\";\n"
		"\t\tbefore = name;\n"
		"\t\tfound = getstatehandle(name);\n"
		"\t\tif (name == before) then same = 1; endif;\n"
		"endstate;\n"
		"endfsm.\n";
	const std::vector<long> values = run(source, {"found", "same"});
	REQUIRE(values.size() == 2);
	CHECK(values[0] > 0);
	CHECK(values[1] == 1);
}

TEST_CASE("getstatehandle in a module answers 0")
{
	const std::string source =
		"module M : integer;\n"
		"\tvar\n"
		"\t\tstatic integer found;\n"
		"\tcode\n"
		"\t\tfound = 5;\n"
		"\t\tfound = getstatehandle(\"start\");\n"
		"\t\treturn(0);\n"
		"endmodule.\n";
	CHECK(run(source, {"found"}) == std::vector<long>{0});
}

} // TEST_SUITE("AblRemaster")
