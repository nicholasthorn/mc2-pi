// code/fit_name.h: a .fit file's name as the lists of maps and saves show it.
#pragma once

#include <cstring>

namespace mc2 {

// Takes a last ".fit", in any case, off the name. One inside it stays.
inline void dropFitExtension (char* name) {
	const size_t length = std::strlen(name);
	if (length < 4)
		return;
	char* end = name + length - 4;
	const auto is = [](char c, char lower) { return c == lower || c == lower - 'a' + 'A'; };
	if (end[0] == '.' && is(end[1], 'f') && is(end[2], 'i') && is(end[3], 't'))
		*end = '\0';
}

} // namespace mc2
