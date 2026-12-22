// mclib/film_source.h
//
// Which file a film is played from, and whose sound goes with it. The MPEG
// decoder opens the film by its path on disk and streams it, so the path has
// to be the active mod's copy (gos_mods.h) where there is one.

#ifndef FILM_SOURCE_H
#define FILM_SOURCE_H

#include <string>
#include <string_view>

struct FilmSource
{
	std::string path;               // on disk; empty when there is no such film
	// The film comes from a mod, and the separate .wav of its name from below
	// that mod: it was made for the film this one replaces, so the film's own
	// sound comes first, if it has any.
	bool ownSoundFirst = false;
};

// film and wave are game paths, such as data/movies/x.mpg and data/sound/x.wav
FilmSource filmSource (std::string_view film, std::string_view wave);

#endif
