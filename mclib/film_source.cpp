#include "film_source.h"

#include "file.h"

FilmSource filmSource (std::string_view film, std::string_view wave)
{
	const FoundFile found = findFile(film);
	return { found.path, (found.rank > FILE_RANK_GAME_FOLDER) && (fileRank(wave) < found.rank) };
}
