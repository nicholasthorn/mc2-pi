// mclib/mlr/meshchecks.h
//
// What an effect's shape from a file must hold before its faces are looked
// at: the 2001 readers took the numbers as they came, and a mod's broken
// shape read and wrote outside its lists (from the remaster, 2cd5f3a4a5).
// Pure logic, for the unit tests.

#ifndef MESHCHECKS_H
#define MESHCHECKS_H

#include <cstddef>
#include <span>

namespace mlr_mesh
{

// Points every index past the vertices at the first one. Returns how many
// indices to keep: none when there are no vertices.
inline std::size_t boundIndices (std::span<unsigned short> indices, std::size_t numVertices)
{
	if (numVertices == 0)
		return 0;
	for (unsigned short& index : indices)
	{
		if (index >= numVertices)
			index = 0;
	}
	return indices.size();
}

// How many polygons, from the first, have at least three corners and all of
// them in the index list. The rest cannot be placed once one is wrong.
inline std::size_t wholePolygons (std::span<const unsigned char> lengths, std::size_t numIndices)
{
	std::size_t whole = 0;
	while ((whole < lengths.size()) && (lengths[whole] >= 3) && (lengths[whole] <= numIndices))
		numIndices -= lengths[whole++];
	return whole;
}

} // namespace mlr_mesh

#endif // MESHCHECKS_H
