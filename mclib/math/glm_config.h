#pragma once
// The one place GLM is configured (planning/future-features/STUFF-TO-GLM.md, from the Vulkan remaster's
// mclib/math/glm_config.h). Include it instead of any <glm/...> header.
// Scalar GLM, pinned to the vendored 1.0.1 (thirdparty/glm): a SIMD path or another GLM version can round differently
// from the corpus that proves the ported operations bit-identical (tests/unit/test_stuff_glm_identity.cpp), so every
// translation unit must see the same configuration.
#ifdef GLM_VERSION
#error Include math/glm_config.h before any GLM header
#endif
#define GLM_FORCE_PURE
// Default constructors initialize (vectors to 0, matrices and quaternions to identity). The Stuff types leave members
// uninitialized; a glm::mat4 that replaces an AffineMatrix4D has a fourth column Stuff never had, which must be
// (0, 0, 0, 1) before a product.
#define GLM_FORCE_CTOR_INIT
#if defined(GLM_FORCE_QUAT_DATA_WXYZ) || defined(GLM_FORCE_QUAT_DATA_XYZW)
#error glm::quat must keep the x, y, z, w storage of Stuff::UnitQuaternion
#endif
// No GLM_FORCE_DEPTH_ZERO_TO_ONE or GLM_FORCE_LEFT_HANDED: they change only glm's projection and view helpers
// (perspective, ortho, lookAt), which engine code does not use; the engine builds its own clip matrices.

// Relative to this header, so every target that compiles an mclib, gosfx or mlr source (the game, the tools, the unit
// tests, the Android build) reaches the vendored copy with no include directory of its own.
#include "../../thirdparty/glm/glm/glm.hpp"
#include "../../thirdparty/glm/glm/gtc/quaternion.hpp"
#include "../../thirdparty/glm/glm/gtc/matrix_inverse.hpp"
#include "../../thirdparty/glm/glm/gtc/type_ptr.hpp"

#if GLM_VERSION_MAJOR != 1 || GLM_VERSION_MINOR != 0 || GLM_VERSION_PATCH != 1
#error The Stuff/GLM identity corpus is pinned to GLM 1.0.1
#endif

static_assert(GLM_CONFIG_SIMD == GLM_DISABLE, "the game's math needs scalar GLM (GLM_FORCE_PURE)");
static_assert(GLM_CONFIG_ALIGNED_GENTYPES == GLM_DISABLE, "aligned GLM gentypes change layout and code paths");
#if defined(GLM_FORCE_INTRINSICS) || defined(GLM_FORCE_DEFAULT_ALIGNED_GENTYPES) || defined(GLM_FORCE_FMA)
#error GLM must not force intrinsics, aligned gentypes or FMA
#endif

// The byte layouts the Stuff types had, which saves and streamed records rely on.
static_assert(sizeof(glm::vec3) == 12 && sizeof(glm::quat) == 16 && sizeof(glm::mat4) == 64, "Stuff byte layouts");

// Operators that compile but round or compare differently from the Stuff ones the engine was written with, so they are
// deleted: Stuff's vector == is tolerant (use mc2::math::closeEnough) and it divides by a scalar through one reciprocal
// (use mc2::math::divide). vec3 / vec3 is identical and stays.
namespace glm {
bool operator==(const vec3&, const vec3&) = delete;
bool operator!=(const vec3&, const vec3&) = delete;
vec3 operator/(const vec3&, float) = delete;
vec3& operator/=(vec3&, float) = delete;
} // namespace glm
