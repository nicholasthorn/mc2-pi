#pragma once
// Stuff:: <-> glm conversions while the port runs (planning/future-features/STUFF-TO-GLM.md); deleted with the last
// Stuff:: math type. From the Vulkan remaster's mclib/math/stuff_glm_bridge.h.
// Index mapping: glm m[column][row] == Stuff M(row, column). Matrix4D, AffineMatrix4D and LinearMatrix4D store
// entries[(column << 2) + row], the glm column-major layout, so the matrices copy as bytes with no transpose. Stuff
// multiplies ROW vectors (p' = p * M): the glm equivalent is glm::vec4(p, 1) * m (mc2::math::transformPoint), never
// m * v.
#include "glm_config.h"
#include "mc2_math.h"

#include <stuff/stuff.hpp>

#include <cstring>

namespace mc2::math {

inline glm::vec3 toGlm(const Stuff::Vector3D& v) { return glm::vec3(v.x, v.y, v.z); }
// UnitQuaternion stores x, y, z, w; glm's constructor takes w first.
inline glm::quat toGlm(const Stuff::UnitQuaternion& q) { return glm::quat(q.w, q.x, q.y, q.z); }
inline Stuff::Vector3D toVector3D(const glm::vec3& v) { return Stuff::Vector3D(v.x, v.y, v.z); }
inline Stuff::Point3D toPoint3D(const glm::vec3& v) { return Stuff::Point3D(v.x, v.y, v.z); }

inline glm::mat4 toGlm(const Stuff::Matrix4D& m)
{
	glm::mat4 g;
	static_assert(sizeof(g) == sizeof(m.entries));
	std::memcpy(&g, m.entries, sizeof(g));
	return g;
}

// An affine matrix is 4 rows by 3 columns; its implicit fourth column is (0, 0, 0, 1). LinearMatrix4D converts through
// its AffineMatrix4D base.
inline glm::mat4 toGlm(const Stuff::AffineMatrix4D& m)
{
	glm::mat4 g(1.0f);
	static_assert(sizeof(m.entries) == 3 * sizeof(glm::vec4));
	std::memcpy(&g, m.entries, sizeof(m.entries));
	return g;
}

inline void fromGlm(Stuff::Matrix4D& out, const glm::mat4& g) { std::memcpy(out.entries, &g, sizeof(out.entries)); }

// Writes the first three columns; the fourth ((0, 0, 0, 1) for an affine source) is dropped. A LinearMatrix4D is an
// AffineMatrix4D: its entries are written as they are, with no re-orthogonalisation.
inline void fromGlm(Stuff::AffineMatrix4D& out, const glm::mat4& g) { std::memcpy(out.entries, &g, sizeof(out.entries)); }

// Stuff's out.Invert(in), by glm's general inverse, written back as out's Stuff type. Not bit identical to Stuff's
// (the identity corpus's inverse rows); used only where the result is drawn, never stored in game state.
template <class Out, class In> inline void invert(Out& out, const In& in) { fromGlm(out, glm::inverse(toGlm(in))); }

// Stuff's Point3D::MultiplyByInverse(p, m): p transformed by the inverse of m, as above.
template <class M> inline Stuff::Point3D pointByInverse(const Stuff::Point3D& p, const M& m)
{
	return toPoint3D(transformPoint(toGlm(p), glm::inverse(toGlm(m))));
}

} // namespace mc2::math
