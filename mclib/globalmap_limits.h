//---------------------------------------------------------------------------
// globalmap_limits.h: the range checks for the counts a global move map
// reads from a mission .pak, and for the areas the map builder numbers.
//
// From the Vulkan remaster's mclib/globalmap_limits.h (16704d09d, 7fd253df3),
// with our limits: the stock MAX_GLOBALMAP_AREAS / MAX_GLOBALMAP_DOORS /
// MAX_MAP_CELL_WIDTH, which move.cpp pins equal with static_asserts. A count
// out of range is mod content to refuse, before it sizes a buffer or walks a
// table; every stock, Omnitech, MC2X and Dark Gray map is well inside them.
//
// Self-contained (no move.h) so the unit tests can use it.
//---------------------------------------------------------------------------

#ifndef GLOBALMAP_LIMITS_H
#define GLOBALMAP_LIMITS_H

namespace mc2::globalmap
{
inline constexpr long kMaxCellsPerSide = 720;
inline constexpr long kMaxAreas = 10000;
inline constexpr long kMaxDoors = 10000;
// The builder refuses an area with more than 255 doors, so a door side links
// at most 255 other doors plus the start and goal scratch links.
inline constexpr long kMaxDoorsPerArea = 255;
inline constexpr long kDoorScratchLinks = 2;
inline constexpr long kMaxLinksPerDoorSide = kMaxDoorsPerArea + kDoorScratchLinks;

// An area count the map's tables (and mover.cpp's per-area scratch) can hold.
inline bool areaCountInRange (long count)
{
	return count >= 0 && count <= kMaxAreas;
}

struct HeaderCounts
{
	long height = 0;
	long width = 0;
	long sectorHeight = 0;
	long sectorWidth = 0;
	long numAreas = 0;
	long numDoors = 0;
	long numDoorInfos = 0;
	long numDoorLinks = 0;
};

// nullptr when every count is in range, else the name of the first one that
// is not. The door info and link tables are bounded by this map's own area and
// door counts, so a header cannot size a table larger than the map it describes.
inline const char* rejectHeaderCounts (const HeaderCounts& c)
{
	if (c.height < 1 || c.height > kMaxCellsPerSide)
		return "height";
	if (c.width < 1 || c.width > kMaxCellsPerSide)
		return "width";
	if (c.sectorHeight < 0 || c.sectorHeight > kMaxCellsPerSide)
		return "sectorHeight";
	if (c.sectorWidth < 0 || c.sectorWidth > kMaxCellsPerSide)
		return "sectorWidth";
	if (!areaCountInRange(c.numAreas))
		return "numAreas";
	if (c.numDoors < 0 || c.numDoors > kMaxDoors)
		return "numDoors";
	if (c.numDoorInfos < 0 || c.numDoorInfos > c.numAreas * kMaxDoorsPerArea)
		return "numDoorInfos";
	if (c.numDoorLinks < 0 || c.numDoorLinks > (c.numDoors + kDoorScratchLinks) * 2 * kMaxLinksPerDoorSide)
		return "numDoorLinks";
	return nullptr;
}
} // namespace mc2::globalmap

#endif
