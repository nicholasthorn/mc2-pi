// tests/unit/test_mc2xlayers.cpp: a stock file name in one mod layer and
// MC2X's name for it in another (mclib/mc2xart.h): the higher layer's is used.

#include "doctest.h"

#include "inifile.h"
#include "mc2xart.h"
#include "mod_scratch.h"
#include "paths.h"

#include <cstring>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using mod_scratch::Scratch;
using mod_scratch::useMod;
using mod_scratch::write;

namespace
{

const std::string kFolder = "mc2xlayers/";

std::string nameOf(const char* stockFile)
{
	char name[128];
	stockOrMC2XFileName(kFolder.c_str(), stockFile, name, sizeof(name));
	return name;
}

// data files are looked up in the art folder's name: point it at the scratch
struct ArtFolder
{
	ArtFolder() : saved(artPath) { std::strcpy(artPath, kFolder.c_str()); }
	~ArtFolder() { std::strcpy(artPath, saved.c_str()); }
	ArtFolder(const ArtFolder&) = delete;
	ArtFolder& operator=(const ArtFolder&) = delete;
	std::string saved;
};

// which file a layout was read from, by the number in it
long layoutValue(const char* name, bool& mc2xName)
{
	FitIniFile file;
	REQUIRE(file.open((kFolder + name).c_str()) == NO_ERR);
	mc2xName = file.openedMC2XName();
	REQUIRE(file.seekBlock("Main") == NO_ERR);
	long value = 0;
	REQUIRE(file.readIdLong("Value", value) == NO_ERR);
	file.close();
	return value;
}

std::string layout(int value)
{
	return "FITini\n[Main]\nl Value = " + std::to_string(value) + "\nFITend\n";
}

} // namespace

TEST_SUITE("MC2XLayers")
{

TEST_CASE("a data file: the higher layer's, under stock's name or MC2X's")
{
	if (mod_scratch::runHasMods())
		return;
	const Scratch scratch(kFolder, { "mc2xtop", "mc2xlow" });
	const fs::path low = fs::path("mods/mc2xlow") / kFolder, top = fs::path("mods/mc2xtop") / kFolder;
	write(kFolder + "compbas.csv");
	write(kFolder + "mc2xcomp.csv");
	write(kFolder + "pilots.csv");
	write(kFolder + "gamesys.fit");
	write(kFolder + "buildings.csv");
	CHECK(nameOf("compbas.csv") == "compbas.csv");      // without mods stock's, as always

	write(top / "mc2xpilots.csv");                      // over the game's
	write(low / "gamesys.fit");
	write(top / "mc2xgsys.fit");                        // over another mod's
	write(low / "mc2x_inv.csv");
	write(top / "buildings.csv");                       // stock's name above MC2X's
	write(top / "corebrain.abx");
	write(top / "mc2xcore.abx");                        // both in one mod
	useMod("mc2xtop", "mc2xlow");
	CHECK(nameOf("compbas.csv") == "compbas.csv");
	CHECK(nameOf("pilots.csv") == "mc2xpilots.csv");
	CHECK(nameOf("gamesys.fit") == "mc2xgsys.fit");
	CHECK(nameOf("buildings.csv") == "buildings.csv");
	CHECK(nameOf("corebrain.abx") == "corebrain.abx");
}

TEST_CASE("a layout: the higher layer's, under stock's name or MC2X's")
{
	if (mod_scratch::runHasMods())
		return;
	const Scratch scratch(kFolder, { "mc2xtop", "mc2xlow" });
	const ArtFolder art;
	const fs::path low = fs::path("mods/mc2xlow") / kFolder, top = fs::path("mods/mc2xtop") / kFolder;
	write(kFolder + "mcl_one.fit", layout(1));
	write(kFolder + "mc2x_one.fit", layout(2));
	write(kFolder + "mcl_two.fit", layout(1));
	write(low / "mc2x_two.fit", layout(3));
	write(low / "mc2x_three.fit", layout(3));
	write(top / "mcl_three.fit", layout(4));
	bool mc2xName = true;
	CHECK(layoutValue("mcl_one.fit", mc2xName) == 1);
	CHECK_FALSE(mc2xName);

	useMod("mc2xtop", "mc2xlow");
	CHECK(layoutValue("mcl_one.fit", mc2xName) == 1);
	CHECK_FALSE(mc2xName);
	CHECK(layoutValue("mcl_two.fit", mc2xName) == 3);
	CHECK(mc2xName);
	CHECK(layoutValue("mcl_three.fit", mc2xName) == 4);
	CHECK_FALSE(mc2xName);
}

} // TEST_SUITE("MC2XLayers")
