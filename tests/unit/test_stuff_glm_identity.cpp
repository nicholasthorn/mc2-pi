// The Stuff:: math against glm, bit for bit (planning/future-features/STUFF-TO-GLM.md). Ported from the Vulkan
// remaster's tests/unit/test_stuff_glm_identity.cpp (c9ff5eebf), adapted to our tree.
//
// Every row runs one Stuff operation and its glm candidate over the same inputs (axis vectors, edge values, then
// 100,000 seeded random cases) and counts the results whose bytes differ. A REQUIRED row fails on one mismatch: the
// port relies on it (a plain glm op shown identical, an exact wrapper from mclib/math/mc2_math.h, the bridge). Other
// rows only characterize: they say which ops a port must not swap for plain glm. Every row is printed.
// On GCC x64 (2026-12-14) the characterized rows that differ are the ones the remaster found: divide, lerp, the angle
// wraps on glm::mod, every inverse, the quaternion normalize, the 4-term vector transform; and the double C sin/cos
// (Stuff::Sin binds sinf with GCC).
#include <stuff/stuff.hpp>
#include <stuff_glm_bridge.h>
#include "math/mc2_xform.h"
#include "doctest.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <random>
#include <string>

#if defined(__FAST_MATH__) || defined(_M_FP_FAST)
#error "Bit identity needs precise floating point (no fast math)"
#endif

namespace {
// The two Stuff::Radian::Normalize bodies (mclib/stuff/angle.cpp, deleted in G4 with the remaster's S5.10), verbatim, as
// the oracle of the exact wrappers that replaced them: the same unqualified fmod as the stuff library (stuff.hpp comes
// before <cmath> here).
float legacyRadianNormalizeStatic(float Value)
{
	float temp = static_cast<float>(fmod(Value, Stuff::Two_Pi));
	if (temp > Stuff::Pi)
		temp -= Stuff::Two_Pi;
	else if (temp <= -Stuff::Pi)
		temp += Stuff::Two_Pi;
	return temp;
}
float legacyRadianNormalizeMember(float angle)
{
	angle = static_cast<float>(fmod(angle, Stuff::Two_Pi));
	if (angle > Stuff::Pi)
		angle -= Stuff::Two_Pi;
	else if (angle < -Stuff::Pi)
		angle += Stuff::Two_Pi;
	return angle;
}

// Stuff::Vector3D::operator=(const YawPitchRange&) (mclib/stuff/vector3d.cpp, deleted in G4 with the remaster's
// S5.13), verbatim.
Stuff::Vector3D legacyPolarToVector(float yaw, float pitch, float range)
{
	Stuff::Vector3D out;
	const Stuff::Scalar azimuthSine = sinf(yaw), azimuthCosine = cosf(yaw), altitudeSine = sinf(pitch),
		altitudeCosine = cosf(pitch);
	out.y = -range * altitudeSine;
	Stuff::Scalar len = range * altitudeCosine;
	out.x = len * azimuthSine;
	out.z = len * azimuthCosine;
	return out;
}

// Stuff::ExtentBox::Union (mclib/stuff/extentbox.cpp, deleted in G4 with the remaster's S5.14) through the Min/Max
// macros of style.hpp, verbatim (checked against ours).
glm::vec3 legacyBoxMin(glm::vec3 a, glm::vec3 b) { return {Min(a.x, b.x), Min(a.y, b.y), Min(a.z, b.z)}; }
glm::vec3 legacyBoxMax(glm::vec3 a, glm::vec3 b) { return {Max(a.x, b.x), Max(a.y, b.y), Max(a.z, b.z)}; }

// Stuff::UnitQuaternion = YawPitchRoll (rotation.cpp, deleted in G4 with the remaster's S5.9): LinearMatrix4D::
// BuildRotation(YawPitchRoll) with SinCosPair's sinf/cosf, then UnitQuaternion = LinearMatrix4D. Verbatim.
Stuff::UnitQuaternion legacyQuaternionFromYawPitchRoll(float yaw, float pitch, float roll)
{
	const Stuff::Scalar xSine = sinf(pitch), xCosine = cosf(pitch), ySine = sinf(yaw), yCosine = cosf(yaw),
		zSine = sinf(roll), zCosine = cosf(roll);
	Stuff::LinearMatrix4D m = Stuff::LinearMatrix4D::Identity;
	m(0, 0) = yCosine * zCosine + xSine * ySine * zSine;
	m(0, 1) = xCosine * zSine;
	m(0, 2) = xSine * yCosine * zSine - ySine * zCosine;
	m(1, 0) = xSine * ySine * zCosine - yCosine * zSine;
	m(1, 1) = xCosine * zCosine;
	m(1, 2) = ySine * zSine + xSine * yCosine * zCosine;
	m(2, 0) = xCosine * ySine;
	m(2, 1) = -xSine;
	m(2, 2) = xCosine * yCosine;
	Stuff::UnitQuaternion q;
	q = m;
	return q;
}

// YawPitchRoll = UnitQuaternion, then YawPitchRoll = LinearMatrix4D (rotation.cpp, deleted in G4 with the remaster's
// S5.9), verbatim: Radian = SinCosPair is Arctan(sine, cosine).
void legacyYawPitchRollFromQuaternion(const Stuff::UnitQuaternion& q, float* yaw, float* pitch, float* roll)
{
	Stuff::LinearMatrix4D matrix;
	matrix.BuildRotation(q);
	const Stuff::Scalar pSine = -matrix(2, 1);
	if (Stuff::Close_Enough(pSine, 1.0f, 0.0001f)) {
		*yaw = Stuff::Arctan(matrix(1, 0), matrix(0, 0));
		*pitch = Stuff::Pi_Over_2;
		*roll = 0.0f;
		return;
	}
	if (Stuff::Close_Enough(pSine, -1.0f, 0.0001f)) {
		*yaw = Stuff::Arctan(matrix(0, 2), matrix(0, 0));
		*pitch = -Stuff::Pi_Over_2;
		*roll = 0.0f;
		return;
	}
	const Stuff::Scalar pCosine = Stuff::Sqrt(1.0f - pSine * pSine);
	*pitch = Stuff::Arctan(pSine, pCosine);
	*yaw = Stuff::Arctan(matrix(2, 0) / pCosine, matrix(2, 2) / pCosine);
	*roll = Stuff::Arctan(matrix(0, 1) / pCosine, matrix(1, 1) / pCosine);
}

constexpr unsigned seed = 0x53545546;
constexpr unsigned randomCases = 100000;

bool same(float a, float b) { return std::memcmp(&a, &b, sizeof(float)) == 0; }

struct Row {
	bool requireIdentity = false;
	unsigned samples = 0, mismatches = 0;
};

struct Corpus {
	std::map<std::string, Row> rows;

	void record(const char* name, bool required, bool equal)
	{
		auto& row = rows[name];
		row.requireIdentity = required;
		++row.samples;
		row.mismatches += !equal;
	}
	void scalar(const char* name, float old, float candidate, bool required = false)
	{
		record(name, required, same(old, candidate));
	}
	void vector(const char* name, const Stuff::Vector3D& old, glm::vec3 candidate, bool required = false)
	{
		record(name, required, same(old.x, candidate.x) && same(old.y, candidate.y) && same(old.z, candidate.z));
	}
	template <class M>
	void matrix(const char* name, const M& old, const glm::mat4& candidate, int columns, bool required = false)
	{
		bool equal = true;
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < columns; ++c)
				equal = equal && same(old(r, c), candidate[c][r]);
		record(name, required, equal);
	}
	void quaternion(const char* name, const Stuff::UnitQuaternion& old, glm::quat candidate, bool required = false)
	{
		record(name, required, same(old.x, candidate.x) && same(old.y, candidate.y) && same(old.z, candidate.z) &&
			same(old.w, candidate.w));
	}
};

using mc2::math::toGlm;

// A finite float with a random sign, exponent and mantissa (no NaN, no infinity, no denormal).
float finite(std::mt19937& rng)
{
	const auto bits = static_cast<std::uint32_t>(rng());
	const auto exponent = 1u + ((bits >> 23) % 253u);
	return std::bit_cast<float>((bits & 0x807fffffu) | (exponent << 23));
}

void vectors(Corpus& corpus, const Stuff::Vector3D& a, const Stuff::Vector3D& b, float t)
{
	const auto ga = toGlm(a), gb = toGlm(b);
	Stuff::Vector3D out;
	corpus.vector("vector.negate", out.Negate(a), -ga, true);
	corpus.vector("vector.add", out.Add(a, b), ga + gb, true);
	corpus.vector("vector.subtract", out.Subtract(a, b), ga - gb, true);
	corpus.vector("vector.scale", out.Multiply(a, t), ga * t, true);
	corpus.vector("vector.component-multiply", out.Multiply(a, b), ga * gb, true);
	corpus.vector("vector.add-scaled", out.AddScaled(a, b, t), ga + gb * t, true);
	corpus.vector("vector.combine", out.Combine(a, t, b, 1.0f - t), t * ga + (1.0f - t) * gb, true);
	corpus.vector("vector.lerp", out.Lerp(a, b, t), glm::mix(ga, gb, t));
	corpus.vector("exact.lerp", out.Lerp(a, b, t), mc2::math::lerp(ga, gb, t), true);
	corpus.vector("vector.cross", out.Cross(a, b), glm::cross(ga, gb), true);
	corpus.scalar("vector.dot", a * b, glm::dot(ga, gb), true);
	corpus.scalar("vector.length-squared", a.GetLengthSquared(), glm::dot(ga, ga), true);
	corpus.scalar("vector.length", a.GetLength(), glm::length(ga), true);
	corpus.scalar("vector.approximate-length", a.GetApproximateLength(), glm::length(ga), true);
	if (!Stuff::Small_Enough(t)) {
		corpus.vector("vector.scalar-divide", out.Divide(a, t), glm::operator/ <float, glm::defaultp>(ga, t));	// deleted in glm_config.h
		corpus.vector("exact.divide", out.Divide(a, t), mc2::math::divide(ga, t), true);
	}
	if (!Stuff::Small_Enough(b.x) && !Stuff::Small_Enough(b.y) && !Stuff::Small_Enough(b.z))
		corpus.vector("vector.component-divide", out.Divide(a, b), ga / gb, true);
	const float length = a.GetLength();
	if (std::isfinite(length) && !Stuff::Small_Enough(length)) {
		corpus.vector("vector.normalize", out.Normalize(a), glm::normalize(ga), true);
		corpus.vector("exact.normalize", out.Normalize(a), mc2::math::normalizeExact(ga), true);
		Stuff::UnitVector3D unit(a);
		corpus.vector("unit-vector.normalize", unit, glm::normalize(ga), true);
		corpus.vector("exact.unit-vector", unit, mc2::math::normalizeExact(ga), true);
	}
	Stuff::Point3D point;
	const mc2::math::Aabb boxA{ga, gb}, boxB{gb, -ga};
	const auto united = mc2::math::unite(boxA, boxB);
	corpus.vector("exact.box-union-min", mc2::math::toVector3D(legacyBoxMin(boxA.min, boxB.min)), united.min, true);
	corpus.vector("exact.box-union-max", mc2::math::toVector3D(legacyBoxMax(boxA.max, boxB.max)), united.max, true);
	{
		// Stuff::Plane (deleted in G4 with the remaster's S5.16): BuildPlane's body, verbatim (Subtract, Cross,
		// UnitVector3D = Vector3D, the Vector3D dot product), against mc2::math::Plane.
		const Stuff::Point3D p0(a), p1(b), p2(Stuff::Vector3D(b.y, a.z, t));
		Stuff::Vector3D v1, v2, axis;
		v1.Subtract(p1, p0);
		v2.Subtract(p2, p1);
		axis.Cross(v1, v2);
		const float axisLength = axis.GetLength();
		if (std::isfinite(axisLength) && !Stuff::Small_Enough(axisLength)) {
			Stuff::UnitVector3D normal;
			normal = axis;
			const float offset = normal * p0;
			mc2::math::Plane plane;
			plane.buildPlane(mc2::math::toGlm(p0), mc2::math::toGlm(p1), mc2::math::toGlm(p2));
			corpus.vector("exact.plane-normal", normal, plane.normal, true);
			corpus.scalar("exact.plane-offset", offset, plane.offset, true);
			corpus.scalar("exact.plane-distance", normal * p2 - offset, plane.distanceTo(mc2::math::toGlm(p2)), true);
			corpus.record("exact.plane-seen-by", true, (normal * p2 > offset) == plane.isSeenBy(mc2::math::toGlm(p2)));
		}
	}
	corpus.vector("point.add", point.Add(a, b), ga + gb, true);
	corpus.vector("point.subtract", point.Subtract(Stuff::Point3D(a), b), ga - gb, true);
	corpus.vector("bridge.vector-round-trip", mc2::math::toVector3D(ga), ga, true);
	corpus.vector("bridge.point-round-trip", mc2::math::toPoint3D(ga), ga, true);
	// Short chains the movers run every frame: a distance, an integration step, a step along a line of sight.
	Stuff::Vector3D delta;
	delta.Subtract(a, b);
	corpus.scalar("chain.path-distance", delta.GetApproximateLength(), glm::distance(ga, gb), true);
	Stuff::Vector3D velocity, position;
	velocity.Multiply(b, t);
	position.Add(a, velocity);
	corpus.vector("chain.mover-integration", position, ga + gb * t, true);
	if (std::isfinite(delta.GetLength()) && !Stuff::Small_Enough(delta.GetLength())) {
		Stuff::Vector3D direction, step;
		direction.Normalize(delta);
		step.Multiply(direction, t);
		position.Add(b, step);
		corpus.vector("chain.line-of-sight-step", position, gb + glm::normalize(ga - gb) * t, true);
	}
}

void scalars(Corpus& corpus, float x, float y)
{
	const float positive = std::fabs(x);
	corpus.scalar("scalar.sqrt", Stuff::Sqrt(positive), glm::sqrt(positive), true);
	corpus.scalar("scalar.approximate-sqrt", Stuff::SqrtApproximate(positive), glm::sqrt(positive), true);
	// The trig rows stay characterized: Stuff's sin and cos bind the float or the double C function by platform (the
	// remaster found MSVC files with only <math.h> bind the double one).
	corpus.scalar("scalar.sin", Stuff::Sin(x), glm::sin(x));
	corpus.scalar("scalar.cos", Stuff::Cos(x), glm::cos(x));
	corpus.scalar("scalar.tan", Stuff::Tan(x), glm::tan(x));
	if (!Stuff::Small_Enough(x) || !Stuff::Small_Enough(y))
		corpus.scalar("scalar.atan2", Stuff::Arctan(y, x), glm::atan(y, x));
	const float bounded = std::isfinite(x) ? x / (1.0f + std::fabs(x)) : 0.0f;
	corpus.scalar("scalar.asin", Stuff::Arcsin(bounded), glm::asin(bounded));
	corpus.scalar("scalar.acos", Stuff::Arccos(bounded), glm::acos(bounded));
	// The double C functions: identical to Stuff only where this file's Stuff::Sin binds the double sin. Characterized:
	// the "scalar.*" rows above say which binding each platform has.
	corpus.scalar("double.sin", Stuff::Sin(x), mc2::math::sinD(x));
	corpus.scalar("double.cos", Stuff::Cos(x), mc2::math::cosD(x));
	if (!Stuff::Small_Enough(x) || !Stuff::Small_Enough(y))
		corpus.scalar("double.atan2", Stuff::Arctan(y, x), mc2::math::atan2D(y, x));
	corpus.scalar("double.acos", Stuff::Arccos(bounded), mc2::math::acosD(bounded));
	corpus.scalar("exact.wrap-static", legacyRadianNormalizeStatic(x), mc2::math::wrapAngleStatic(x), true);
	corpus.scalar("exact.wrap-member", legacyRadianNormalizeMember(x), mc2::math::wrapAngleMember(x), true);
	corpus.vector("exact.polar-to-vector", legacyPolarToVector(x, y, x - y),
		mc2::math::polarToVector(mc2::math::YawPitchRange(x, y, x - y)), true);
	// G4 (S5.6): SinCosPair is gone; its sites call sinf/cosf (Stuff) or glm::sin/cos (gosFX tube).
	corpus.scalar("angle.sincos-sin", sinf(x), glm::sin(x));
	corpus.scalar("angle.sincos-cos", cosf(x), glm::cos(x));
	corpus.scalar("angle.wrap-static", mc2::math::wrapAngleStatic(x), glm::mod(x + Stuff::Pi, Stuff::Two_Pi) - Stuff::Pi);
}

void matrices(Corpus& corpus, std::mt19937& rng, unsigned index)
{
	auto smallRand = [&]() { return (static_cast<float>(rng() >> 8) / 16777216.0f - 0.5f) * 4.0f; };
	Stuff::AffineMatrix4D a, b, out;
	for (int r = 0; r < 4; ++r)
		for (int c = 0; c < 3; ++c) {
			a(r, c) = smallRand();
			b(r, c) = smallRand();
		}
	// Positive, tiny and negative determinants reach the general-inverse fallback.
	if (index % 8 < 4) {
		for (int r = 0; r < 3; ++r)
			for (int c = 0; c < 3; ++c)
				a(r, c) = r == c ? 1.0f : 0.0f;
		a(2, 2) = index % 8 == 0 ? 0x1p-22f : (index % 8 == 1 ? -1.0f : (index % 8 == 2 ? 0.0f : 0x1p-12f));
	}
	const auto ga = toGlm(a), gb = toGlm(b);
	{
		Stuff::AffineMatrix4D back;
		mc2::math::fromGlm(back, ga);
		corpus.matrix("bridge.affine-round-trip", back, ga, 3, true);
	}
	out.Multiply(a, b);
	corpus.matrix("affine.multiply", out, ga * gb, 3);
	Stuff::Vector3D v(smallRand(), smallRand(), smallRand()), transformed;
	transformed.Multiply(v, a);
	corpus.vector("vector.affine-transform", transformed, glm::vec3(glm::vec4(toGlm(v), 0.0f) * ga));
	corpus.vector("exact.transform-vector", transformed, mc2::math::transformVector(toGlm(v), ga), true);
	Stuff::Point3D p(v), point;
	point.Multiply(p, a);
	corpus.vector("exact.transform-point", point, mc2::math::transformPoint(toGlm(p), ga), true);
	Stuff::Point3D world;
	world.Multiply(point, b);
	corpus.vector("chain.row-transform", world,
		mc2::math::transformPoint(mc2::math::transformPoint(toGlm(p), ga), gb), true);
	const float determinant = a(0, 0) * (a(1, 1) * a(2, 2) - a(1, 2) * a(2, 1)) +
		a(0, 1) * (a(1, 2) * a(2, 0) - a(1, 0) * a(2, 2)) + a(0, 2) * (a(1, 0) * a(2, 1) - a(1, 1) * a(2, 0));
	if (!Stuff::Small_Enough(determinant)) {
		out.Invert(a);
		corpus.matrix("affine.inverse", out, glm::inverse(ga), 3);
	}
	Stuff::Matrix4D ma, mb, mo;
	ma = a;
	mb = b;
	ma(0, 3) = smallRand();
	mb(1, 3) = smallRand();
	const auto gma = toGlm(ma), gmb = toGlm(mb);
	{
		Stuff::Matrix4D back;
		mc2::math::fromGlm(back, gma);
		corpus.matrix("bridge.matrix-round-trip", back, gma, 4, true);
	}
	mo.Multiply(ma, mb);
	corpus.matrix("matrix.multiply", mo, gma * gmb, 4, true);
	mo.Invert(ma);
	corpus.matrix("matrix.inverse", mo, glm::inverse(gma), 4);
	Stuff::LinearMatrix4D la(true), lb(true), lo;
	const float turn = smallRand(), turnSine = sinf(turn), turnCosine = cosf(turn);
	la(0, 0) = turnCosine;
	la(0, 1) = turnSine;
	la(1, 0) = -turnSine;
	la(1, 1) = turnCosine;
	lb(3, 0) = smallRand();
	lb(3, 1) = smallRand();
	lb(3, 2) = smallRand();
	lo.Multiply(la, lb);
	corpus.matrix("linear.multiply", lo, toGlm(la) * toGlm(lb), 3, true);
	lo.Invert(la);
	corpus.matrix("linear.inverse", lo, glm::inverse(toGlm(la)), 3);
	transformed.MultiplyByInverse(v, la);
	corpus.vector("vector.inverse-transform", transformed,
		glm::vec3(glm::vec4(toGlm(v), 0.0f) * glm::inverse(toGlm(la))));
	const float halfA = smallRand(), halfB = smallRand();
	const Stuff::UnitQuaternion qa(std::sin(halfA), 0.0f, 0.0f, std::cos(halfA));
	const Stuff::UnitQuaternion qb(0.0f, std::sin(halfB), 0.0f, std::cos(halfB));
	const glm::quat gqa(qa.w, qa.x, qa.y, qa.z), gqb(qb.w, qb.x, qb.y, qb.z);
	Stuff::UnitQuaternion qo;
	qo.Multiply(qa, qb);
	corpus.quaternion("quaternion.multiply", qo, gqb * gqa, true);
	qo = qa;
	qo.Normalize();
	corpus.quaternion("quaternion.normalize", qo, glm::normalize(gqa));
	{
		// The notation-file quaternion conversions (S5.9); every 16th case at each pitch pole, for the singular branches.
		const float yaw = smallRand(), roll = smallRand();
		const float pitch = index % 16 == 0 ? Stuff::Pi_Over_2 : (index % 16 == 1 ? -Stuff::Pi_Over_2 : smallRand());
		const Stuff::UnitQuaternion legacy = legacyQuaternionFromYawPitchRoll(yaw, pitch, roll),
			ported = Stuff::Quaternion_From_Yaw_Pitch_Roll(yaw, pitch, roll);
		corpus.record("exact.ypr-to-quaternion", true, same(legacy.x, ported.x) && same(legacy.y, ported.y) &&
			same(legacy.z, ported.z) && same(legacy.w, ported.w));
		float oy = 0.0f, op = 0.0f, orr = 0.0f, ny = 0.0f, np = 0.0f, nr = 0.0f;
		legacyYawPitchRollFromQuaternion(legacy, &oy, &op, &orr);
		Stuff::Yaw_Pitch_Roll_From_Quaternion(legacy, &ny, &np, &nr);
		// Arctan and Sqrt are Stuff inlines on the C functions: MSVC binds them per file (float or double), and the copy
		// here is in another file than rotation.cpp, where the old and the new body both live. Required elsewhere.
#if defined(_MSC_VER)
		constexpr bool sameFileBinding = false;
#else
		constexpr bool sameFileBinding = true;
#endif
		corpus.record("exact.quaternion-to-ypr", sameFileBinding, same(oy, ny) && same(op, np) && same(orr, nr));
	}
}
// The G5 transform adapters (mclib/math/mc2_xform.h) against the Stuff bodies they copy, on general rotations (every
// angle random, not the one-axis turns of linear.multiply above), every 16th case at a pole or a half turn.
void xforms(Corpus& corpus, std::mt19937& rng, unsigned index)
{
	namespace mm = mc2::math;
	// Arctan and tan are Stuff inlines or calls on the C functions: MSVC binds them per file (float or double), and
	// rotation.cpp and matrix.cpp are other files than this one. Required elsewhere.
#if defined(_MSC_VER)
	constexpr bool sameFileBinding = false;
#else
	constexpr bool sameFileBinding = true;
#endif
	auto smallRand = [&]() { return (static_cast<float>(rng() >> 8) / 16777216.0f - 0.5f) * 4.0f; };
	const float pitch = smallRand(), roll = smallRand();
	const float yaw = index % 16 == 0 ? Stuff::Pi_Over_2 : (index % 16 == 1 ? -Stuff::Pi_Over_2 : smallRand());
	const Stuff::EulerAngles angles(pitch, yaw, roll);
	const mm::Euler euler(pitch, yaw, roll);

	Stuff::LinearMatrix4D ra(true), rb(true), lo;
	ra.BuildRotation(angles);
	ra(3, 0) = smallRand();
	ra(3, 1) = smallRand();
	ra(3, 2) = smallRand();
	rb.BuildRotation(Stuff::EulerAngles(smallRand(), smallRand(), smallRand()));
	rb(3, 0) = smallRand();
	rb(3, 1) = smallRand();
	rb(3, 2) = smallRand();
	glm::mat4 gra(1.0f);
	mm::buildRotation(gra, euler);
	mm::buildTranslation(gra, glm::vec3(ra(3, 0), ra(3, 1), ra(3, 2)));
	corpus.matrix("exact.rotation-from-euler", ra, gra, 3, true);
	const glm::mat4 grb = toGlm(rb);
	lo.Multiply(ra, rb);
	corpus.matrix("exact.affine-multiply", lo, mm::multiplyAffine(gra, grb), 3, true);
	corpus.matrix("linear.multiply-general", lo, gra * grb, 3);
	{
		Stuff::AffineMatrix4D a, b, out;
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 3; ++c) {
				a(r, c) = smallRand();
				b(r, c) = smallRand();
			}
		out.Multiply(a, b);
		corpus.matrix("exact.affine-multiply", out, mm::multiplyAffine(toGlm(a), toGlm(b)), 3, true);
	}
	{
		// Matrix4D::Multiply(const AffineMatrix4D&, const Matrix4D&): a shape or effect to clip space.
		Stuff::Matrix4D full, product;
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 4; ++c)
				full(r, c) = smallRand();
		product.Multiply(ra, full);
		const glm::mat4 gfull = toGlm(full);
		corpus.matrix("exact.affine-full-multiply", product, mm::multiplyAffineFull(gra, gfull), 4, true);
		corpus.matrix("glm.affine-full-multiply", product, gra * gfull, 4);
		// Vector4D::Multiply through a full matrix, from a point (Camera::projectZ) and from a Vector4D
		// (Camera::inverseProjectZ, overlayToEye).
		const Stuff::Point3D point(smallRand(), smallRand(), smallRand());
		const Stuff::Vector4D clip(smallRand(), smallRand(), smallRand(), smallRand());
		Stuff::Vector4D byStuff, byGlm;
		const auto sameClip = [&] {
			return same(byStuff.x, byGlm.x) && same(byStuff.y, byGlm.y) && same(byStuff.z, byGlm.z) && same(byStuff.w, byGlm.w);
		};
		byStuff = Stuff::multiply(point, full);
		byGlm.MultiplyPoint(toGlm(point), gfull);
		corpus.record("exact.point-to-clip", true, sameClip());
		byStuff = Stuff::multiply(clip, full);
		byGlm.Multiply(clip, gfull);
		corpus.record("exact.vector4-full-multiply", true, sameClip());
	}
	{
		// The fuzzy == of Vector3D and UnitQuaternion, near the threshold.
		const Stuff::Vector3D va(smallRand(), smallRand(), smallRand());
		const float d = 0.01f * smallRand();
		const Stuff::Vector3D vb(va.x + d, va.y - d * 0.5f, va.z + d * 0.25f);
		corpus.record("exact.close-enough-vector", true, (va == vb) == mm::closeEnough(toGlm(va), toGlm(vb)));
		const Stuff::UnitQuaternion qa(va.x, va.y, va.z, d), qb(vb.x, vb.y, vb.z, -d);
		corpus.record("exact.close-enough-quat", true, Stuff::Close_Enough(qa, qb, Stuff::SMALL) ==
			mm::closeEnough(glm::quat(qa.w, qa.x, qa.y, qa.z), glm::quat(qb.w, qb.x, qb.y, qb.z)));
	}
	lo.Invert(ra);
	corpus.matrix("exact.invert-rigid", lo, mm::invertRigid(gra), 3, true);
	{
		Stuff::LinearMatrix4D n(ra);
		n(0, 2) += smallRand();
		glm::mat4 gn = toGlm(n);
		n.Normalize();
		corpus.matrix("exact.reorthogonalize", n, mm::reorthogonalize(gn), 3, true);
	}

	// A quaternion, sometimes near a half turn (w close to 0), and one that is not unit length.
	Stuff::UnitQuaternion q;
	q = angles;
	const glm::quat gq = mm::quatFromEuler(euler);
	corpus.quaternion("exact.quat-from-euler", q, gq, true);
	Stuff::LinearMatrix4D qm(true);
	if (index % 16 == 2) {
		qm.BuildRotation(Stuff::EulerAngles(Stuff::Pi, smallRand() * 0.001f, smallRand() * 0.001f));
		Stuff::UnitQuaternion half;
		half = qm;
		corpus.quaternion("exact.quat-from-rotation", half, mm::quatFromRotation(toGlm(qm)), true);
	}
	qm.BuildRotation(q);
	glm::mat4 gqm(1.0f);
	mm::buildRotation(gqm, gq);
	corpus.matrix("exact.rotation-from-quat", qm, gqm, 3, true);
	{
		Stuff::UnitQuaternion fromMatrix;
		fromMatrix = ra;
		corpus.quaternion("exact.quat-from-rotation", fromMatrix, mm::quatFromRotation(gra), true);
		corpus.quaternion("glm.quat-cast", fromMatrix,
			glm::normalize(glm::quat_cast(glm::transpose(glm::mat3(gra)))));
	}
	{
		Stuff::UnitQuaternion raw(smallRand(), smallRand(), smallRand(), smallRand()), n(raw);
		n.Normalize();
		glm::quat gn(raw.w, raw.x, raw.y, raw.z);
		corpus.quaternion("exact.quat-normalize", n, mm::normalizeQuat(gn), true);
	}
	{
		Stuff::UnitQuaternion qo;
		qo.Multiply(q, rb);
		corpus.quaternion("exact.quat-times-matrix", qo, mm::multiply(gq, grb), true);
		Stuff::LinearMatrix4D mo;
		mo.Multiply(rb, q);
		corpus.matrix("exact.matrix-times-quat", mo, mm::multiply(grb, gq), 3, true);
	}
	{
		Stuff::EulerAngles e;
		e = ra;
		const mm::Euler ge = mm::eulerFromRotation(gra);
		corpus.record("exact.euler-from-rotation", sameFileBinding,
			same(e.pitch, ge.pitch) && same(e.yaw, ge.yaw) && same(e.roll, ge.roll));
		Stuff::Vector3D rv;
		rv = q;
		corpus.vector("exact.rotation-vector-from-quat", rv, mm::rotationVectorFromQuat(gq), sameFileBinding);
	}
	{
		const Stuff::Vector3D v(smallRand(), smallRand(), smallRand());
		Stuff::UnitQuaternion fromVector;
		fromVector = v;
		corpus.quaternion("exact.quat-from-rotation-vector", fromVector, mm::quatFromRotationVector(toGlm(v)), true);
	}
	{
		Stuff::LinearMatrix4D al(ra);
		glm::mat4 gal = gra;
		const Stuff::Vector3D target(smallRand(), smallRand(), smallRand());
		const int pointing = static_cast<int>(index % 3), rotating = static_cast<int>((index / 3) % 3);
		if (pointing != rotating) {
			const int minor = index % 2 == 0 ? -1 : 3 - pointing - rotating;
			al.AlignLocalAxisToWorldVector(target, pointing, rotating, minor);
			mm::alignLocalAxisToWorldVector(gal, toGlm(target), pointing, rotating, minor);
			corpus.matrix("exact.align-axis", al, gal, 3, true);
		}
	}
	{
		Stuff::Vector3D axis;
		const Stuff::AffineMatrix4D& affine = ra;	// LinearMatrix4D hides the Vector3D getters
		affine.GetLocalForwardInWorld(&axis);
		corpus.vector("exact.local-forward", axis, mm::localForwardInWorld(gra), true);
		affine.GetLocalRightInWorld(&axis);
		corpus.vector("exact.local-right", axis, mm::localRightInWorld(gra), true);
		affine.GetWorldRightInLocal(&axis);
		corpus.vector("exact.world-right", axis, mm::worldRightInLocal(gra), true);
	}
	{
		const float nearClip = 0.5f + std::fabs(smallRand()), farClip = nearClip + 100.0f + std::fabs(smallRand()) * 100.0f;
		const float fov = 0.3f + std::fabs(smallRand()) * 0.5f, aspect = 0.5f + std::fabs(smallRand()) * 0.5f;
		Stuff::Matrix4D sp;
		sp.SetPerspective(nearClip, farClip, fov, aspect);
		glm::mat4 gp(1.0f);
		mm::setPerspective(gp, nearClip, farClip, fov, aspect);
		corpus.matrix("exact.set-perspective", sp, gp, 4, true);
		float sn, sf, sh, sa, gn, gf, gh, ga;
		sp.GetPerspective(&sn, &sf, &sh, &sa);
		mm::getPerspective(gp, &gn, &gf, &gh, &ga);
		corpus.record("exact.get-perspective", sameFileBinding,
			same(sn, gn) && same(sf, gf) && same(sh, gh) && same(sa, ga));
	}
	{
		Stuff::OBB obb(ra, Stuff::Vector3D(smallRand(), smallRand(), smallRand()), std::fabs(smallRand())), moved;
		moved.Multiply(obb, rb);
		const mm::Obb gm = mm::multiply(mm::Obb(gra, toGlm(obb.axisExtents), obb.sphereRadius), grb);
		corpus.matrix("exact.obb-multiply", moved.localToParent, gm.localToParent, 3, true);
		corpus.record("exact.obb-multiply", true, same(moved.sphereRadius, gm.sphereRadius) &&
			same(moved.axisExtents.x, gm.axisExtents.x) && same(moved.axisExtents.z, gm.axisExtents.z));
		// OBB::Union: some pairs nest (either way), the rest are merged.
		Stuff::OBB other(rb, obb.axisExtents, std::fabs(smallRand()) * (index % 3 == 0 ? 0.01f : 2.0f)), merged(obb);
		merged.Union(obb, other);
		const mm::Obb gu = mm::unite(mm::Obb(gra, toGlm(obb.axisExtents), obb.sphereRadius),
			mm::Obb(grb, toGlm(other.axisExtents), other.sphereRadius));
		corpus.matrix("exact.obb-union", merged.localToParent, gu.localToParent, 3, true);
		corpus.record("exact.obb-union", true, same(merged.sphereRadius, gu.sphereRadius) &&
			same(merged.axisExtents.x, gu.axisExtents.x) && same(merged.axisExtents.y, gu.axisExtents.y) &&
			same(merged.axisExtents.z, gu.axisExtents.z));
	}
}
} // namespace

TEST_CASE("Stuff/glm identity corpus: the exact wrappers and the bridge match Stuff bit for bit")
{
	CHECK_FALSE(same(0.0f, -0.0f));
	CHECK_FALSE(same(1.0f, std::nextafter(1.0f, 2.0f)));
	REQUIRE(std::numeric_limits<float>::is_iec559);
	Corpus corpus;
	std::mt19937 rng(seed);
	const std::array axes{Stuff::Vector3D(1, 0, 0), Stuff::Vector3D(0, 1, 0), Stuff::Vector3D(0, 0, 1),
		Stuff::Vector3D(0, 0, 0)};
	for (const auto& a : axes)
		for (const auto& b : axes)
			vectors(corpus, a, b, 0.5f);
	const std::array edges{0.0f, -0.0f, std::numeric_limits<float>::denorm_min(),
		-std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::min(), 1e-30f, -1e-30f, 1e30f, -1e30f,
		std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), 1.0f, -1.0f, Stuff::Pi, -Stuff::Pi,
		Stuff::Two_Pi, -Stuff::Two_Pi};
	for (float x : edges)
		for (float y : edges) {
			vectors(corpus, Stuff::Vector3D(x, y, x), Stuff::Vector3D(y, x, y), 0.25f);
			scalars(corpus, x, y);
		}
	for (unsigned i = 0; i < randomCases; ++i) {
		const float x = finite(rng), y = finite(rng), z = finite(rng);
		const float u = finite(rng), v = finite(rng), w = finite(rng);
		vectors(corpus, Stuff::Vector3D(x, y, z), Stuff::Vector3D(u, v, w),
			static_cast<float>(rng() >> 8) / 16777216.0f);
		scalars(corpus, x, y);
		matrices(corpus, rng, i);
		xforms(corpus, rng, i);
	}
	std::printf("[STUFF_GLM] seed=%u random_cases=%u glm=1.0.1 scalar\n", seed, randomCases);
	for (const auto& [name, row] : corpus.rows) {
		std::printf("[STUFF_GLM] op=%s samples=%u mismatches=%u %s\n", name.c_str(), row.samples, row.mismatches,
			row.requireIdentity ? "required" : "characterized");
		INFO(name);
		CHECK(row.samples > 0);
		if (row.requireIdentity)
			CHECK(row.mismatches == 0);
	}
}

namespace {
// Anywhere on a large map.
constexpr float mapReach = 100000.0f;

// A rigid transform like a camera's, a shape's or an effect's: a random
// rotation and a translation anywhere on a large map.
Stuff::LinearMatrix4D rigid(std::mt19937& rng)
{
	std::uniform_real_distribution<float> angle(-Stuff::Pi, Stuff::Pi), place(-mapReach, mapReach);
	Stuff::LinearMatrix4D m(true);
	m.BuildRotation(Stuff::EulerAngles(angle(rng), angle(rng), angle(rng)));
	m.BuildTranslation(Stuff::Point3D(place(rng), place(rng), place(rng)));
	return m;
}

// How far b is from a, relative to the size of the values involved.
float relative(float a, float b, float size) { return std::fabs(a - b) / (1.0f + size); }

// The same, the worst of the three components.
float relative(const Stuff::Point3D& a, const glm::vec3& b, float size)
{
	return std::max({relative(a.x, b.x, size), relative(a.y, b.y, size), relative(a.z, b.z, size)});
}

glm::vec3 dehomogenise(const Stuff::Vector4D& v) { return glm::vec3(v.x / v.w, v.y / v.w, v.z / v.w); }
} // namespace

// G3 (STUFF-TO-GLM.md) moves the render-side inverses (camera, shapes, gosFX,
// MLR) to glm::inverse. They are not bit identical to Stuff's (the corpus rows
// above), so they are only taken where nothing in the game state reads them;
// this checks the difference stays at rounding level for the matrices those
// paths invert.
TEST_CASE("Stuff/glm render inverses agree with Stuff to rounding")
{
	using mc2::math::invert;
	std::mt19937 rng(seed);
	std::uniform_real_distribution<float> place(-mapReach, mapReach), depth(10.0f, 5000.0f), lateral(-1.0f, 1.0f);
	float worstInverse = 0.0f, worstPoint = 0.0f, worstUnproject = 0.0f, worstStuffUnproject = 0.0f;
	for (int i = 0; i < 2000; ++i) {
		const Stuff::LinearMatrix4D m = rigid(rng);
		Stuff::LinearMatrix4D old, candidate;
		old.Invert(m);
		invert(candidate, m);
		const float size = std::fabs(m(3, 0)) + std::fabs(m(3, 1)) + std::fabs(m(3, 2));
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 3; ++c)
				worstInverse = std::max(worstInverse, relative(old(r, c), candidate(r, c), size));

		const Stuff::Point3D p(place(rng), place(rng), place(rng));
		Stuff::Point3D oldPoint;
		oldPoint.MultiplyByInverse(p, m);
		const Stuff::Point3D newPoint = mc2::math::pointByInverse(p, m);
		const float pointSize = size + std::fabs(p.x) + std::fabs(p.y) + std::fabs(p.z);
		worstPoint = std::max(worstPoint, relative(oldPoint, toGlm(newPoint), pointSize));

		// The camera: clipToWorld from worldToClip, as camera.cpp builds them,
		// then a point in view projected and brought back through each.
		Stuff::Matrix4D cameraToClip, worldToClip, oldClipToWorld, newClipToWorld;
		cameraToClip.SetPerspective(1.0f, 20000.0f, 1.2f, 0.75f);
		worldToClip.Multiply(old, cameraToClip);
		oldClipToWorld.Invert(worldToClip);
		invert(newClipToWorld, worldToClip);
		const float d = depth(rng);
		Stuff::Point3D inCamera(lateral(rng) * d * 0.5f, lateral(rng) * d * 0.5f, d), world;
		world.Multiply(inCamera, m);
		const Stuff::Vector4D clip = Stuff::multiply(world, worldToClip);
		const Stuff::Vector4D oldBack = Stuff::multiply(clip, oldClipToWorld);
		const Stuff::Vector4D newBack = Stuff::multiply(clip, newClipToWorld);
		const float reach = size + d;
		worstStuffUnproject = std::max(worstStuffUnproject, relative(world, dehomogenise(oldBack), reach));
		worstUnproject = std::max(worstUnproject, relative(world, dehomogenise(newBack), reach));
	}
	std::printf("[STUFF_GLM] render inverses, worst relative difference: inverse=%g point=%g; unproject error, Stuff=%g glm=%g\n",
		worstInverse, worstPoint, worstStuffUnproject, worstUnproject);
	CHECK(worstInverse < 1e-5f);
	CHECK(worstPoint < 1e-5f);
	// A float perspective inverse loses about three digits in both: glm must
	// bring points back no worse than Stuff does.
	CHECK(worstUnproject <= 1.25f * worstStuffUnproject);
}
