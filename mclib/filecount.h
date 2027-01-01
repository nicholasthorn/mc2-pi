// mclib/filecount.h: a count read from a data file, checked before it sizes or
// indexes a table.
#pragma once

#include <utils/mc2log.h>

#include <algorithm>
#include <type_traits>

namespace mc2 {

// The count, or the nearest end of least..most with a line in the log.
template <class T>
T fileCount (T count, std::type_identity_t<T> least, std::type_identity_t<T> most, const char* file, const char* key)
{
	if (count >= least && count <= most)
		return count;
	const T used = std::clamp<T>(count, least, most);
	MC2_LOG(Assets, Warn, "{}: {} = {} is outside {} to {}; {} is used", file, key, count, least, most, used);
	return used;
}

} // namespace mc2
