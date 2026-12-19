// gui/rect_count_clamp.h
//
// Rectcount comes from a FIT file and sizes the rects[] array of the drop
// list and the combo box. The widgets index rects[0..2] whatever the count,
// and add every rect as a child (MAX_CHILDREN is 64). Pure logic, for the
// unit tests. Back-ported from the remaster (99ffd978e).

#ifndef RECT_COUNT_CLAMP_H
#define RECT_COUNT_CLAMP_H

inline constexpr long DROPDOWN_MAX_RECTS = 60;
inline constexpr long DROPDOWN_MIN_RECTS = 3;

inline constexpr long clampDropdownRectCount(long fileCount)
{
	return fileCount < 0 ? 0 : (fileCount > DROPDOWN_MAX_RECTS ? DROPDOWN_MAX_RECTS : fileCount);
}

// aRect slots to allocate for a clamped count: rects[2] always exists
inline constexpr long dropdownRectAllocCount(long clampedCount)
{
	return clampedCount < DROPDOWN_MIN_RECTS ? DROPDOWN_MIN_RECTS : clampedCount;
}

#endif
