// mclib/msl_text.h
//
// Text helper for the ASE parser in msl.cpp. Pure logic, for the unit tests.
// Back-ported from the remaster (a72da200f).

#ifndef MSL_TEXT_H
#define MSL_TEXT_H

#include <cstddef>
#include <cstring>

// GetNextLine's callers pass a 1024-byte line buffer
inline constexpr std::size_t MSL_LINE_BUFFER_SIZE = 1024;

// Copies the line after rawData's first '\n' into result, terminated and at
// most resultSize - 1 characters. rawData must be terminated. With no newline
// the result is empty (the old loop scanned past the terminator), and a long
// line is cut to fit (the old copy overran the buffer).
inline void mslNextLineAfterFirstNewline(const char* rawData, char* result,
	std::size_t resultSize = MSL_LINE_BUFFER_SIZE)
{
	result[0] = 0;
	const char* newline = std::strchr(rawData, '\n');
	if (!newline)
		return;
	const char* start = newline + 1;
	const char* end = std::strchr(start, '\n');
	std::size_t length = end ? static_cast<std::size_t>(end - start) : std::strlen(start);
	if (length > resultSize - 1)
		length = resultSize - 1;
	std::memcpy(result, start, length);
	result[length] = 0;
}

#endif
