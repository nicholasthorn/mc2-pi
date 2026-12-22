// tests/unit/test_terrain_cache.cpp: where terrain transitions are cached
// when mods run, and when a shipped list still holds (mclib/terrain_cache.h).

#include "doctest.h"

#include "terrain_cache.h"
#include "gos_mods.h"
#include "Gates/gate.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace
{

const std::string kTextures = "terrtest/textures/";

fs::path in(const char* mod)
{
	return fs::path("mods") / mod / kTextures;
}

void write(const fs::path& path, const char* text)
{
	fs::create_directories(path.parent_path());
	std::ofstream(path) << text;
}

void useMod(const char* dependency)
{
	write("mods/terrtop/mod.json", ("{\"id\": \"terrtop\", \"dependencies\": [\"" + std::string(dependency) + "\"]}").c_str());
	char prog[] = "mc2", flag[] = "-mod", id[] = "terrtop";
	char* argv[] = { prog, flag, id };
	REQUIRE(gos_ModsInit(3, argv));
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
		fs::remove_all("terrtest", ec);
		for (const char* mod : { "terrtop", "terrred", "terrblue", "terrplain" })
			fs::remove_all(fs::path("mods") / mod, ec);
		fs::remove("mods", ec);     // only when empty
	}
};

TerrainCache cacheNow(const std::string& mission = "m1", long tileSize = 64)
{
	return terrainCacheFor(kTextures, kTextures + mission + ".lst", tileSize);
}

} // namespace

TEST_SUITE("TerrainCache")
{

TEST_CASE("terrain transitions are kept apart by the mods' tiles they come from")
{
	if (mc2::gate::isSet<"MC2_ACTIVE_MOD">() || mc2::gate::isSet<"MC2_MOD_DEPS">())
		return;     // the run's own mods would be read instead
	Scratch scratch;
	write(kTextures + "m1.lst", "x");
	write(in("terrred") / "64" / "cement_1.tga", "red");
	write(in("terrblue") / "32overlays" / "road0000.tga", "blue");
	write(in("terrblue") / "m2.lst", "x");
	write(fs::path("mods/terrplain/terrtest/missions/m1.fit"), "x");

	// without mods: the texture folder, as always
	CHECK(cacheNow().folder == kTextures);
	CHECK(cacheNow().shippedListGood);

	useMod("terrred");
	const TerrainCache red = cacheNow();
	CHECK(red.folder.starts_with("mods/terrtop/cache/terrain-"));
	CHECK(red.folder.back() == '/');
	CHECK(red.folder == cacheNow().folder);
	CHECK(red.folder == cacheNow("m3").folder);         // shared by the missions
	CHECK_FALSE(red.shippedListGood);                   // the game's list has the game's cement
	CHECK(cacheNow("m1", 128).folder != red.folder);    // another TerrainTextureRes

	useMod("terrblue");
	const TerrainCache blue = cacheNow();
	CHECK(blue.folder != red.folder);
	CHECK_FALSE(blue.shippedListGood);
	CHECK(cacheNow("m2").shippedListGood);              // shipped with its tiles

	// back to the first: its own again
	useMod("terrred");
	CHECK(cacheNow().folder == red.folder);

	// an edited tile, and one the active mod adds above everything
	write(in("terrred") / "64" / "cement_1.tga", "dark red");
	const TerrainCache edited = cacheNow();
	CHECK(edited.folder != red.folder);
	write(in("terrtop") / "textures.fit", "FITini");
	CHECK(cacheNow().folder != edited.folder);

	// mods that leave the ground alone keep the game's list
	fs::remove_all(in("terrtop"));
	useMod("terrplain");
	CHECK(cacheNow().shippedListGood);
	CHECK(cacheNow().folder.starts_with("mods/terrtop/cache/terrain-"));
}

} // TEST_SUITE("TerrainCache")
