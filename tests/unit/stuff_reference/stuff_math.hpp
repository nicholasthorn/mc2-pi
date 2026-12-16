#pragma once
// The 2001 Stuff math types (vectors, matrices, rotations, OBB), moved here when the engine went to glm
// (planning/future-features/STUFF-TO-GLM.md, G6). Nothing in the game uses them. They are the reference that
// test_stuff_glm_identity.cpp holds the glm code to, so a new compiler or glm version cannot change results unseen.
// Do not edit or use them elsewhere.
#include <stuff/stuff.hpp>
#include <stuff/vector4d.hpp>

#include "vector3d.hpp"
#include "unitvector.hpp"
#include "point3d.hpp"
#include "matrix.hpp"
#include "affinematrix.hpp"
#include "linearmatrix.hpp"
#include "rotation.hpp"
#include "obb.hpp"

namespace Stuff {

// The products Vector4D had on the Stuff matrices, verbatim.
inline Vector4D multiply(const Vector4D& v, const Matrix4D& m)
{
	return Vector4D(
		v.x*m(0,0) + v.y*m(1,0) + v.z*m(2,0) + v.w*m(3,0),
		v.x*m(0,1) + v.y*m(1,1) + v.z*m(2,1) + v.w*m(3,1),
		v.x*m(0,2) + v.y*m(1,2) + v.z*m(2,2) + v.w*m(3,2),
		v.x*m(0,3) + v.y*m(1,3) + v.z*m(2,3) + v.w*m(3,3));
}
inline Vector4D multiply(const Point3D& v, const Matrix4D& m)
{
	return Vector4D(
		v.x*m(0,0) + v.y*m(1,0) + v.z*m(2,0) + m(3,0),
		v.x*m(0,1) + v.y*m(1,1) + v.z*m(2,1) + m(3,1),
		v.x*m(0,2) + v.y*m(1,2) + v.z*m(2,2) + m(3,2),
		v.x*m(0,3) + v.y*m(1,3) + v.z*m(2,3) + m(3,3));
}

} // namespace Stuff
