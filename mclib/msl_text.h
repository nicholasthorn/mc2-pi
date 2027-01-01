// mclib/msl_text.h
//
// Animation helpers for msl.cpp. Pure logic, for the unit tests.
// Back-ported from the remaster (53878137a).

#ifndef MSL_TEXT_H
#define MSL_TEXT_H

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
