// mclib/msl_text.h
//
// Text and animation helpers for msl.cpp. Pure logic, for the unit tests.
// Back-ported from the remaster (a72da200f, 53878137a).

#ifndef MSL_TEXT_H
#define MSL_TEXT_H

#include <cstddef>
#include <algorithm>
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
	const std::size_t length = std::min(end ? static_cast<std::size_t>(end - start) : std::strlen(start), resultSize - 1);
	std::memcpy(result, start, length);
	result[length] = 0;
}

// Index into an animation track of numFrames frames for a frame number: valid
// frames pass through, others clamp to the track's ends (0 for an empty track).
inline long mslClampFrameIndex(long frame, unsigned long numFrames)
{
	if (numFrames == 0 || frame < 0)
		return 0;
	if (static_cast<unsigned long>(frame) >= numFrames)
		return static_cast<long>(numFrames) - 1;
	return frame;
}

#endif
