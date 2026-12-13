// tests/unit/test_fcurve.cpp
//
// gosFX::ComplexCurve, the keyed curves effects (.fx) animate with. A curve
// with no keys, which a damaged or hand-made effect can hold, loads and
// evaluates to 0; a time before the first key uses the first key.
//
// Ported from mc2-vulkan-remastered tests/unit/test_vfx_frozen_clouds.cpp
// "carbon_mclib/empty and pre-first-key curves are bounded" (c5bc87466,
// fix eacb1e922). Before it, loading an empty curve read m_keys[-1], and
// evaluating one, or any curve before its first key, read the key before
// the array.

#include "doctest.h"

#include "stuff/stuff.hpp"
#include "gosfx/gosfx.hpp"

namespace
{

struct CurveClasses
{
	CurveClasses()
	{
		Stuff::RegisteredClass::InitializeClass();
		Stuff::MemoryStream::InitializeClass();
	}
	~CurveClasses()
	{
		Stuff::MemoryStream::TerminateClass();
		Stuff::RegisteredClass::TerminateClass();
	}
};

} // namespace

TEST_SUITE("gosFX")
{

TEST_CASE("an empty ComplexCurve loads and evaluates to 0; before the first key the first key is used")
{
	CurveClasses classes;
	unsigned count = 0;		// a key array with no keys
	Stuff::MemoryStream stream(&count, sizeof(count));
	gosFX::ComplexCurve curve(&stream, 15);
	CHECK(curve.GetKeyCount() == 0);
	CHECK(curve.ComputeValue(0.0f, 0.0f) == 0.0f);
	CHECK(curve.ComputeSlope(0.0f) == 0.0f);

	curve.SetCurve(2.0f);
	curve[0].SetLinearKey(0.5f, 2.0f, 6.0f, 1.0f);	// from 2 at 0.5 to 6 at 1.5
	CHECK(curve.ComputeValue(0.0f, 0.0f) == doctest::Approx(0.0f));
	CHECK(curve.ComputeSlope(0.0f) == doctest::Approx(4.0f));
	CHECK(curve.ComputeValue(1.0f, 0.0f) == doctest::Approx(4.0f));
}

} // TEST_SUITE("gosFX")
