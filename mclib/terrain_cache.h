// mclib/terrain_cache.h
//
// Where a mission's terrain transitions (.txm, and the .lst that names a
// mission's) are cached when mods run. They are painted from many files: the
// tiles, their masks, the overlays and textures.fit, any of which a mod may
// replace. So a run with mods keeps the ones it makes in a folder named after
// all the versions of those files, the mods' and the game folder's: other mods,
// or a file changed in any of them, get another folder.

#ifndef TERRAIN_CACHE_H
#define TERRAIN_CACHE_H

#include <string>
#include <string_view>

struct TerrainCache
{
	// Where this run keeps what it makes, ending in '/': the texture folder
	// itself without mods.
	std::string folder;
	// Whether a list in the texture folder, the game's or a mod's, still goes
	// with the tiles: false when a mod above it replaces some of them.
	bool shippedListGood = true;
};

// textureFolder: data/textures/. list: the mission's .lst there. tileSize:
// the side of a tile (TerrainTextureRes).
TerrainCache terrainCacheFor (std::string_view textureFolder, std::string_view list, long tileSize);

#endif
