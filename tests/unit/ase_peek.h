// tests/unit/ase_peek.h: the engine's shapes and animations with their lists
// open, for the tests and the fuzz target of mclib/tgl_parse.cpp.
// ase_shim.cpp has what the rest of tgl.cpp and msl.cpp would define.

#ifndef ASE_PEEK_H
#define ASE_PEEK_H

#include "msl.h"

#include <span>

namespace ase_peek
{

struct Model : TG_TypeMultiShape
{
	using TG_TypeMultiShape::listOfTextures;
	using TG_TypeMultiShape::listOfTypeShapes;
	using TG_TypeMultiShape::maxBox;
	using TG_TypeMultiShape::minBox;
	using TG_TypeMultiShape::numTG_TypeShapes;
	using TG_TypeMultiShape::numTextures;
};

struct Movement : TG_AnimateShape
{
	using TG_AnimateShape::count;
	using TG_AnimateShape::listOfAnimation;
};

// A node's vertices and triangles; none for a helper.
struct Shape : TG_TypeShape
{
	explicit Shape(TG_TypeNode* node)
	{
		if (node->GetNodeType() != SHAPE_NODE)
			return;
		TG_TypeShape& shape = *static_cast<TG_TypeShape*>(node);
		vertices = { shape.*(&Shape::listOfTypeVertices), shape.*(&Shape::numTypeVertices) };
		triangles = { shape.*(&Shape::listOfTypeTriangles), shape.*(&Shape::numTypeTriangles) };
	}
	std::span<const TG_TypeVertex> vertices;
	std::span<const TG_TypeTriangle> triangles;
};

} // namespace ase_peek

#endif // ASE_PEEK_H
