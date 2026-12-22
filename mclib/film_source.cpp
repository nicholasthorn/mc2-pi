#include "film_source.h"

#include "file.h"

FilmSource filmSource (std::string_view film, std::string_view wave)
{
	FilmSource source;
	source.path = loosePath(film);
	const long rank = fileRank(film);
	source.ownSoundFirst = !source.path.empty() && (rank > FILE_RANK_GAME_FOLDER) && (fileRank(wave) < rank);
	return source;
}
