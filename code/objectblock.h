// code/objectblock.h
//
// Which terrain block a placed object is counted in (blocks of 20 x 20 tiles),
// and the vertex inside it.

#pragma once

#include <algorithm>

namespace mc2
{

struct ObjectBlock
{
	int block;
	int vertex;
	bool moved;	// past the block table: counted in the nearest block instead
};

// blocksSide: Terrain::blocksMapSide, at least 1. Only a tile whose block is
// not in the table moves. One just off a side can land in another row's block,
// as it always has: the order of the objects, and so old saves, depend on it.
constexpr ObjectBlock objectBlock(int tileRow, int tileCol, int blocksSide)
{
	constexpr int side = 20;
	// wider than int: a broken position can be any tile
	const long long block = static_cast<long long>(tileRow / side) * blocksSide + tileCol / side;
	const bool moved = block < 0 || block >= static_cast<long long>(blocksSide) * blocksSide;
	if (moved)
	{
		tileRow = std::clamp(tileRow, 0, blocksSide * side - 1);
		tileCol = std::clamp(tileCol, 0, blocksSide * side - 1);
	}
	return {(tileRow / side) * blocksSide + tileCol / side, (tileRow % side) * side + tileCol % side, moved};
}

} // namespace mc2
