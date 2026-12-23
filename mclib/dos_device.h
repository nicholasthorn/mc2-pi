// mclib/dos_device.h -- the names Windows keeps for devices, in any folder.
#pragma once

#include <string_view>

namespace mc2 {

// stem: a file's name before its first '.', in lower case
constexpr bool isDosDevice(std::string_view stem)
{
	if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul")
		return true;
	return stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '0' && stem[3] <= '9';
}

} // namespace mc2
