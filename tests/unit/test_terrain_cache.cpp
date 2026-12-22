// tests/unit/test_terrain_cache.cpp: where terrain transitions are cached
// when mods run, and when a shipped list still holds (mclib/terrain_cache.h).

#include "doctest.h"

#include "terrain_cache.h"
#include "mod_scratch.h"

#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using mod_scratch::useMod;
using mod_scratch::write;

namespace
{

const std::string kTextures = "terrtest/data/textures/";

fs::path in(const char* mod)
{
	return fs::path("mods") / mod / kTextures;
}

TerrainCache cacheNow(const std::string& mission = "m1", long tileSize = 64)
{
	return terrainCacheFor(kTextures, kTextures + mission + ".lst", tileSize);
}

} // namespace

TEST_SUITE("TerrainCache")
{

TEST_CASE("terrain transitions are kept apart by the mods' tiles they come from")
{
	if (mod_scratch::runHasMods())
		return;
	const mod_scratch::Scratch scratch("terrtest", { "terrtop", "terrred", "terrblue", "terrplain" });
	write(kTextures + "m1.lst", "x");
	write(in("terrred") / "64" / "cement_1.tga", "red");
	write(in("terrblue") / "64overlays" / "road0000.tga", "blue");
	write(in("terrblue") / "m2.lst", "x");
	write(fs::path("mods/terrplain/terrtest/missions/m1.fit"), "x");

	// without mods: the texture folder, as always
	CHECK(cacheNow().folder == kTextures);
	CHECK(cacheNow().shippedListGood);

	useMod("terrtop", "terrred");
	const TerrainCache red = cacheNow();
	CHECK(red.folder.starts_with("mods/terrtop/cache/terrain-"));
	CHECK(red.folder.back() == '/');
	CHECK(red.folder == cacheNow().folder);
	CHECK(red.folder == cacheNow("m3").folder);         // shared by the missions
	CHECK_FALSE(red.shippedListGood);                   // the game's list has the game's cement
	CHECK(cacheNow("m1", 128).folder != red.folder);    // another TerrainTextureRes

	useMod("terrtop", "terrblue");
	const TerrainCache blue = cacheNow();
	CHECK(blue.folder != red.folder);
	CHECK_FALSE(blue.shippedListGood);
	CHECK(cacheNow("m2").shippedListGood);              // shipped with its tiles

	// back to the first: its own again
	useMod("terrtop", "terrred");
	CHECK(cacheNow().folder == red.folder);

	// an edited tile, and one the active mod adds above everything
	write(in("terrred") / "64" / "cement_1.tga", "dark red");
	const TerrainCache edited = cacheNow();
	CHECK(edited.folder != red.folder);
	write(in("terrred") / "64" / fs::path(u8"\u043a\u043e\u043f\u0438\u044f \u5730.tga"), "x");  // in no one code page
	CHECK(cacheNow().folder != edited.folder);
	write(in("terrtop") / "textures.fit", "FITini");
	CHECK(cacheNow().folder != edited.folder);

	// mods that leave the ground alone keep the game's list
	fs::remove_all(in("terrtop"));
	useMod("terrtop", "terrplain");
	CHECK(cacheNow().shippedListGood);
	CHECK(cacheNow().folder.starts_with("mods/terrtop/cache/terrain-"));
}

TEST_CASE("a changed tile gives another cache folder, in the game folder or a mod")
{
	if (mod_scratch::runHasMods())
		return;
	const std::string archive = "terrtest/textures.fst";
	const mod_scratch::Scratch scratch("terrtest", { "terrtop" });
	write(fs::path(kTextures) / "64" / "grass_1.tga", "green");
	write(in("terrtop") / "64" / "cement_1.tga", "red");
	useMod("terrtop");
	const std::string first = cacheNow().folder;

	// the game's own tiles are painted into the mod's edges
	write(fs::path(kTextures) / "64" / "grass_1.tga", "dark green");
	const std::string stockTile = cacheNow().folder;
	CHECK(stockTile != first);
	write(archive, "an archive of tiles");
	const std::string stockArchive = cacheNow().folder;
	CHECK(stockArchive != stockTile);

	// another picture of the same size, given the old one's date (a mod
	// unpacked from an archive that dates every file alike)
	const fs::path tile = in("terrtop") / "64" / "cement_1.tga";
	const auto time = fs::last_write_time(tile);
	std::this_thread::sleep_for(std::chrono::milliseconds(50));     // past the file system's clock step
	write(tile, "tan");
	fs::last_write_time(tile, time);
	CHECK(cacheNow().folder != stockArchive);
}

TEST_CASE("a mod with no more than an archive of tiles counts")
{
	if (mod_scratch::runHasMods())
		return;
	const mod_scratch::Scratch scratch("terrtest", { "terrtop" });
	write(kTextures + "m1.lst", "x");
	useMod("terrtop");
	const std::string before = cacheNow().folder;
	CHECK(cacheNow().shippedListGood);
	write("mods/terrtop/terrtest/textures.fst", "an archive of tiles");
	CHECK(cacheNow().folder != before);
	CHECK_FALSE(cacheNow().shippedListGood);
}

} // TEST_SUITE("TerrainCache")
