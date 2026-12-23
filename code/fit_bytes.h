// code/fit_bytes.h -- a FIT file held in memory, as a save's packets are.
#pragma once

#include "inifile.h"

#include <cstddef>

namespace mc2::save {

// Opens fit over the bytes, which must outlive it: FitIniFile reads them
// through a parent File, not a copy.
inline long openFitBytes(FitIniFile& fit, const void* bytes, std::size_t size)
{
	File memory;
	const long result = memory.open(static_cast<const char*>(bytes), static_cast<int>(size));
	return result == NO_ERR ? fit.open(&memory, static_cast<unsigned long>(size)) : result;
}

} // namespace mc2::save
