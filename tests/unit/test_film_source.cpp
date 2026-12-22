// tests/unit/test_film_source.cpp: which film file is played, and whose sound
// (mclib/film_source.h).

#include "doctest.h"

#include "film_source.h"
#include "file.h"
#include "mod_scratch.h"

#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using mod_scratch::Scratch;
using mod_scratch::write;

namespace
{

FilmSource film(const std::string& name)
{
	return filmSource("filmtest/movies/" + name + ".mpg", "filmtest/sound/" + name + ".wav");
}

} // namespace

TEST_SUITE("FilmSource")
{

TEST_CASE("a film and its sound come from the highest layer that has them")
{
	if (mod_scratch::runHasMods())
		return;
	const Scratch scratch("filmtest", { "filmlow", "filmtop" });
	const fs::path base = "filmtest";
	const fs::path low = fs::path("mods") / "filmlow" / base, top = fs::path("mods") / "filmtop" / base;

	write(base / "movies" / "stock.mpg");
	write(base / "sound" / "stock.wav");
	write(base / "movies" / "silent.mpg");
	write(base / "movies" / "both.mpg");
	write(base / "sound" / "both.wav");
	write(base / "sound" / "calls.wav");

	// without mods: the game folder's film, and its .wav as always
	CHECK(film("stock").path == "filmtest/movies/stock.mpg");
	CHECK_FALSE(film("stock").ownSoundFirst);
	CHECK_FALSE(film("silent").ownSoundFirst);
	CHECK(film("missing").path.empty());
	CHECK_FALSE(film("missing").ownSoundFirst);

	write(low / "movies" / "both.mpg");
	write(top / "movies" / "modonly.mpg");
	write(top / "sound" / "stock.wav");             // a new voice for the stock film
	write(low / "movies" / "calls.mpg");
	write(low / "sound" / "calls.wav");
	write(top / "movies" / "redub.mpg");
	write(low / "movies" / "redub.mpg");
	write(low / "sound" / "redub.wav");
	mod_scratch::useMod("filmtop", "filmlow");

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

TEST_CASE("where a file is found, by a data file's own spelling")
{
	const Scratch scratch("filmtest", {});
	write("filmtest/movies/stock.mpg");
	CHECK(findFile("FilmTest\\Movies\\Stock.MPG").path == "filmtest/movies/stock.mpg");
	CHECK(findFile("FilmTest\\Movies\\Stock.MPG").rank == FILE_RANK_GAME_FOLDER);
	CHECK(findFile("./filmtest/movies/stock.mpg").path == "./filmtest/movies/stock.mpg");
	CHECK(findFile("filmtest/movies/none.mpg").path.empty());
	CHECK(findFile("filmtest/movies/none.mpg").rank == 0);
	CHECK(findFile("filmtest/movies").rank == 0);       // a folder is no file
}

} // TEST_SUITE("FilmSource")
