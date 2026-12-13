// tests/unit/test_abl_longline.cpp
//
// An ABL source line may run past the scanner's 2048-byte line buffer
// (MAXLEN_SOURCELINE): Magic Enhanced AI's FixABL output has such lines. The
// buffer is refilled mid-token, so a word across the cut still scans whole.
//
// Ported from mc2-vulkan-remastered tests/unit/test_abl_magic_compat.cpp
// "ABLCompile/source line beyond the legacy 2048 byte limit compiles"
// (c5bc87466). It passes here unchanged, so the remaster's fix (the limit
// raised to 8192, d378993d7) is not needed; the case pins the behaviour. Their
// other case compiles every campaign warrior against the Magic library from
// an installed game and mod.

#include "doctest.h"

#include "ablscan.h"
#include "ablenv.h"
#include "fuzz/fuzz_targets.h"

#include <string>

TEST_SUITE("AblLongLine")
{

TEST_CASE("an ABL source line past the old 2048 byte limit compiles")
{
	// the cut fell inside "result": neither half is a valid statement
	const std::string source = "module longline : integer;\n\tvar\n\t\tstatic integer result;\n\tcode\n"
		+ std::string(2045, ' ') + "result = 1;\n\t\treturn(result);\nendmodule.\n";
	const long handle = ablTestCompile(source.c_str());
	CHECK(handle >= 0);
	if (handle >= 0)
	{
		ABLModule m;
		REQUIRE(m.init(handle) == 0);
		m.execute();
		CHECK(m.getStaticInteger((char *)"result") == 1);
		m.destroy();
		ablTestClose();
	}
}

} // TEST_SUITE("AblLongLine")
