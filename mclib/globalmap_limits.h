//---------------------------------------------------------------------------
// globalmap_limits.h: the range checks for the counts a global move map
// reads from a mission .pak, and for the areas the map builder numbers.
//
// From the Vulkan remaster's mclib/globalmap_limits.h (16704d09d, 7fd253df3).
// The area and door limits are the stock MAX_GLOBALMAP_AREAS /
// MAX_GLOBALMAP_DOORS, which move.cpp pins equal with static_asserts: fixed
// tables (and mover.cpp's per-area scratch) are sized by them. No table is
// sized by the cell count: the area map is allocated from the header's own
// height and width, so the cell limit only bounds that allocation, and is the
// remaster's 3,072 a side. (MAX_MAP_CELL_WIDTH, 720, is the terrain part-id
// stride, not a map size: MC2X's REAP3 maps are 900 x 900 cells.) A count out
// of range is mod content to refuse, before it sizes a buffer or walks a
// table; every stock, Omnitech, MC2X and Dark Gray map is inside them.
//
// Self-contained (no move.h) so the unit tests can use it.
//---------------------------------------------------------------------------

#ifndef GLOBALMAP_LIMITS_H
#define GLOBALMAP_LIMITS_H

#include <span>
#include <vector>

namespace mc2::globalmap
{
inline constexpr long kMaxCellsPerSide = 3072;
inline constexpr long kMaxAreas = 10000;
inline constexpr long kMaxDoors = 10000;
// The builder refuses an area with more than 255 doors, so a door side links
// at most 255 other doors plus the start and goal scratch links.
inline constexpr long kMaxDoorsPerArea = 255;
inline constexpr long kDoorScratchLinks = 2;
inline constexpr long kMaxLinksPerDoorSide = kMaxDoorsPerArea + kDoorScratchLinks;

// Cells a gate, wall or land bridge area records (MAX_CELLS_PER_SUB_AREA in
// move.h); a cell past the last is left out (remaster e6c776256).
inline constexpr long kMaxCellsPerSpecialArea = 49;

inline bool specialAreaCellFits (long numCells)
{
	return numCells >= 0 && numCells < kMaxCellsPerSpecialArea;
}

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

// The door table as a save has it: a copy without a path search's
// working values, so that saving leaves the map in play alone (remaster 78955b333).
template <class Door>
std::vector<Door> doorsForSave (std::span<const Door> doors)
{
	std::vector<Door> copy(doors.begin(), doors.end());
	for (Door& door : copy)
	{
		door.parent = 0;
		door.fromAreaIndex = 0;
		door.flags = 0;
		door.g = 0;
		door.hPrime = 0;
		door.fPrime = 0;
	}
	return copy;
}
} // namespace mc2::globalmap

#endif
