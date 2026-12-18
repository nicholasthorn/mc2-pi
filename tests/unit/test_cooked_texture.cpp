// tests/unit/test_cooked_texture.cpp: when <name>.ktx2 is read in place of
// <name>.tga (mclib/cooked_texture.h).

#include "doctest.h"

#include "cooked_texture.h"
#include "file.h"
#include "gos_mods.h"
#include "Gates/gate.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace
{

void touch(const fs::path& path)
{
	fs::create_directories(path.parent_path());
	std::ofstream(path) << "x";
}

// scratch files, removed however the test ends, and no mod left active
struct Scratch
{
	~Scratch()
	{
		char prog[] = "mc2";
		char* argv[] = { prog };
		gos_ModsInit(1, argv);
		std::error_code ec;
		fs::remove_all("cooktest", ec);
		fs::remove_all(fs::path("mods") / "cooklow", ec);
		fs::remove_all(fs::path("mods") / "cooktop", ec);
		fs::remove("mods", ec);     // only when empty
	}
};

} // namespace

TEST_SUITE("CookedTexture")
{

TEST_CASE("the cooked file is read when it hides the TGA or stands alone")
{
	if (mc2::gate::isSet<"MC2_ACTIVE_MOD">() || mc2::gate::isSet<"MC2_MOD_DEPS">())
		return;     // the run's own mods would be read instead
	Scratch scratch;
	const std::string none;
	const fs::path low = fs::path("mods") / "cooklow", top = fs::path("mods") / "cooktop";

	touch("cooktest/both.tga");
	touch("cooktest/both.ktx2");
	touch("cooktest/cooked.ktx2");
	touch("cooktest/plain.tga");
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

	touch(top / "cooktest" / "plain.ktx2");         // over the game folder's TGA
	touch(top / "cooktest" / "both.tga");           // and a TGA over its .ktx2
	touch(low / "cooktest" / "edited.ktx2");
	touch(top / "cooktest" / "edited.tga");
	touch(top / "cooktest" / "shipped.ktx2");
	touch(low / "cooktest" / "shipped.tga");
	std::ofstream(low / "mod.json") << "{\"id\": \"cooklow\"}";
	std::ofstream(top / "mod.json") << "{\"id\": \"cooktop\", \"dependencies\": [\"cooklow\"]}";
	char prog[] = "mc2", flag[] = "-mod", id[] = "cooktop";
	char* argv[] = { prog, flag, id };
	REQUIRE(gos_ModsInit(3, argv));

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
