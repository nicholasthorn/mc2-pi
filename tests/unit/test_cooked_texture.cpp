// tests/unit/test_cooked_texture.cpp: when <name>.ktx2 is read in place of
// <name>.tga (mclib/cooked_texture.h).

#include "doctest.h"

#include "cooked_texture.h"
#include "file.h"
#include "mod_scratch.h"

#include <filesystem>
#include <string>

namespace fs = std::filesystem;

using mod_scratch::write;

TEST_SUITE("CookedTexture")
{

TEST_CASE("the cooked file is read when it hides the TGA or stands alone")
{
	if (mod_scratch::runHasMods())
		return;
	const mod_scratch::Scratch scratch("cooktest", { "cooklow", "cooktop" });
	const std::string none;
	const fs::path low = fs::path("mods") / "cooklow", top = fs::path("mods") / "cooktop";

	write("cooktest/both.tga");
	write("cooktest/both.ktx2");
	write("cooktest/cooked.ktx2");
	write("cooktest/plain.tga");
	CHECK(cookedTextureFor("cooktest/both.tga") == none);
	CHECK(cookedTextureFor("cooktest/cooked.tga") == "cooktest/cooked.ktx2");
	CHECK(cookedTextureFor("cooktest/plain.tga") == none);
	CHECK(cookedTextureFor("cooktest/missing.tga") == none);
	CHECK(cookedTextureFor("cooktest/cooked.jpg") == none);
	CHECK(cookedTextureFor("tga") == none);

	CHECK(textureFileExists("cooktest/plain.tga"));
	CHECK(textureFileExists("cooktest/cooked.tga"));
	CHECK_FALSE(textureFileExists("cooktest/missing.tga"));

	// a data file's own spelling, as File::open takes it
	CHECK(cookedTextureFor("cooktest\\Cooked.TGA") == "cooktest\\Cooked.ktx2");

	write(top / "cooktest" / "plain.ktx2");         // over the game folder's TGA
	write(top / "cooktest" / "both.tga");           // and a TGA over its .ktx2
	write(low / "cooktest" / "edited.ktx2");
	write(top / "cooktest" / "edited.tga");
	write(top / "cooktest" / "shipped.ktx2");
	write(low / "cooktest" / "shipped.tga");
	mod_scratch::useMod("cooktop", "cooklow");

	CHECK(fileRank("cooktest/missing.tga") == 0);
	CHECK(fileRank("cooktest/cooked.ktx2") == 2);
	CHECK(fileRank("cooktest/shipped.tga") == 3);
	CHECK(fileRank("cooktest/shipped.ktx2") == 4);
	CHECK(cookedTextureFor("cooktest/plain.tga") == "cooktest/plain.ktx2");
	CHECK(cookedTextureFor("cooktest/both.tga") == none);
	CHECK(cookedTextureFor("cooktest/edited.tga") == none);
	CHECK(cookedTextureFor("cooktest/shipped.tga") == "cooktest/shipped.ktx2");
}

TEST_CASE("a cooked file's verdict is worked out once per texture and use")
{
	CookedTextureVerdicts verdicts;
	int checks = 0;
	auto usable = [&] { ++checks; return std::string(); };
	auto damaged = [&] { ++checks; return std::string("damaged"); };

	CHECK(verdicts.find("tex/detail.tga", false, usable).empty());
	CHECK(verdicts.find("tex/detail.tga", false, damaged).empty());     // kept, not asked again
	CHECK(checks == 1);

	// painted is a different question, with its own answer
	CHECK(verdicts.find("tex/detail.tga", true, damaged) == "damaged");
	CHECK(verdicts.find("tex/detail.tga", true, usable) == "damaged");
	CHECK(verdicts.find("tex/water.tga", false, damaged) == "damaged");
	CHECK(checks == 3);

	verdicts.clear();
	CHECK(verdicts.find("tex/detail.tga", true, usable).empty());
	CHECK(checks == 4);
}

} // TEST_SUITE("CookedTexture")
