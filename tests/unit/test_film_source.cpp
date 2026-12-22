// tests/unit/test_film_source.cpp: which film file is played, and whose sound
// (mclib/film_source.h).

#include "doctest.h"

#include "film_source.h"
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
		fs::remove_all("filmtest", ec);
		fs::remove_all(fs::path("mods") / "filmlow", ec);
		fs::remove_all(fs::path("mods") / "filmtop", ec);
		fs::remove("mods", ec);     // only when empty
	}
};

FilmSource film(const std::string& name)
{
	return filmSource("filmtest/movies/" + name + ".mpg", "filmtest/sound/" + name + ".wav");
}

} // namespace

TEST_SUITE("FilmSource")
{

TEST_CASE("a film and its sound come from the highest layer that has them")
{
	if (mc2::gate::isSet<"MC2_ACTIVE_MOD">() || mc2::gate::isSet<"MC2_MOD_DEPS">())
		return;     // the run's own mods would be read instead
	Scratch scratch;
	const fs::path base = "filmtest";
	const fs::path low = fs::path("mods") / "filmlow" / base, top = fs::path("mods") / "filmtop" / base;

	touch(base / "movies" / "stock.mpg");
	touch(base / "sound" / "stock.wav");
	touch(base / "movies" / "silent.mpg");
	touch(base / "movies" / "both.mpg");
	touch(base / "sound" / "both.wav");
	touch(base / "sound" / "calls.wav");

	// without mods: the game folder's film, and its .wav as always
	CHECK(film("stock").path == "filmtest/movies/stock.mpg");
	CHECK_FALSE(film("stock").ownSoundFirst);
	CHECK_FALSE(film("silent").ownSoundFirst);
	CHECK(film("missing").path.empty());
	CHECK_FALSE(film("missing").ownSoundFirst);

	touch(low / "movies" / "both.mpg");
	touch(top / "movies" / "modonly.mpg");
	touch(top / "sound" / "stock.wav");             // a new voice for the stock film
	touch(low / "movies" / "calls.mpg");
	touch(low / "sound" / "calls.wav");
	touch(top / "movies" / "redub.mpg");
	touch(low / "movies" / "redub.mpg");
	touch(low / "sound" / "redub.wav");
	std::ofstream(fs::path("mods") / "filmlow" / "mod.json") << "{\"id\": \"filmlow\"}";
	std::ofstream(fs::path("mods") / "filmtop" / "mod.json") << "{\"id\": \"filmtop\", \"dependencies\": [\"filmlow\"]}";
	char prog[] = "mc2", flag[] = "-mod", id[] = "filmtop";
	char* argv[] = { prog, flag, id };
	REQUIRE(gos_ModsInit(3, argv));

	CHECK(film("modonly").path == "mods/filmtop/filmtest/movies/modonly.mpg");
	CHECK(film("modonly").ownSoundFirst);

	// a mod's film over the game's: the game's .wav is for the other film
	CHECK(film("both").path == "mods/filmlow/filmtest/movies/both.mpg");
	CHECK(film("both").ownSoundFirst);

	// the mod's own .wav goes with its film
	CHECK(film("calls").path == "mods/filmlow/filmtest/movies/calls.mpg");
	CHECK_FALSE(film("calls").ownSoundFirst);

	// a mod may replace the sound alone
	CHECK(film("stock").path == "filmtest/movies/stock.mpg");
	CHECK_FALSE(film("stock").ownSoundFirst);

	// between two mods as between a mod and the game
	CHECK(film("redub").path == "mods/filmtop/filmtest/movies/redub.mpg");
	CHECK(film("redub").ownSoundFirst);

	// what the mods do not have still comes from the game folder
	CHECK(film("silent").path == "filmtest/movies/silent.mpg");
	CHECK_FALSE(film("silent").ownSoundFirst);
}

TEST_CASE("a loose file's path on disk, by a data file's own spelling")
{
	Scratch scratch;
	touch("filmtest/movies/stock.mpg");
	CHECK(loosePath("FilmTest\\Movies\\Stock.MPG") == "filmtest/movies/stock.mpg");
	CHECK(loosePath("./filmtest/movies/stock.mpg") == "./filmtest/movies/stock.mpg");
	CHECK(loosePath("filmtest/movies/none.mpg").empty());
	CHECK(loosePath("filmtest/movies").empty());        // a folder is no file
}

} // TEST_SUITE("FilmSource")
