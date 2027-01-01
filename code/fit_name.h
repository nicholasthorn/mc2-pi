// code/fit_name.h: a .fit file's name as the lists of maps and saves show it.
#pragma once

#include "platform_str.h"

#include <cstring>

namespace mc2 {

// Takes a last ".fit", in any case, off the name. One inside it stays.
inline void dropFitExtension (char* name) {
	const size_t length = std::strlen(name);
	if (length >= 4 && S_stricmp(name + length - 4, ".fit") == 0)
		name[length - 4] = '\0';
}

} // namespace mc2
