// Drawing between ticks (mclib/draw_blend.h, SIM-TICK.md step 3b).
#include "doctest.h"

#include "../../mclib/draw_blend.h"

#include <cmath>

using mc2::sim::BlendPose;
using mc2::sim::blendPose;

namespace {

BlendPose at(float x, float yawDegrees)
{
    BlendPose p;
    p.pos = glm::vec3(x, 0.0f, 0.0f);
    p.rot = glm::angleAxis(glm::radians(yawDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
    return p;
}

float yawOf(const BlendPose& p)
{
    return glm::degrees(2.0f * std::atan2(p.rot.y, p.rot.w));
}

} // namespace

TEST_CASE("draw blend: between the last two ticks by alpha")
{
    BlendPose out;
    REQUIRE(blendPose(at(0.0f, 0.0f), at(10.0f, 90.0f), 0.25f, out));
    CHECK(out.pos.x == doctest::Approx(2.5f));
    CHECK(yawOf(out) == doctest::Approx(22.5f).epsilon(0.001));

    REQUIRE(blendPose(at(0.0f, 0.0f), at(10.0f, 90.0f), 0.0f, out));
    CHECK(out.pos.x == doctest::Approx(0.0f));
    CHECK(yawOf(out) == doctest::Approx(0.0f).epsilon(0.001));
}

TEST_CASE("draw blend: alpha 1 is the last tick's pose, drawn as it is")
{
    BlendPose out;
    CHECK_FALSE(blendPose(at(0.0f, 0.0f), at(10.0f, 0.0f), 1.0f, out));
    CHECK_FALSE(blendPose(at(0.0f, 0.0f), at(10.0f, 0.0f), 1.5f, out));
}

TEST_CASE("draw blend: a jump is not slid")
{
    BlendPose out;
    CHECK_FALSE(blendPose(at(0.0f, 0.0f), at(mc2::sim::kMaxBlendStep + 1.0f, 0.0f), 0.5f, out));
    CHECK(blendPose(at(0.0f, 0.0f), at(mc2::sim::kMaxBlendStep - 1.0f, 0.0f), 0.5f, out));
}

TEST_CASE("draw blend: a heading turns the shorter way round")
{
    BlendPose out;
    // 170 to -170 degrees is 20 degrees through 180, not 340 through 0
    REQUIRE(blendPose(at(0.0f, 170.0f), at(0.0f, -170.0f), 0.5f, out));
    CHECK(std::fabs(yawOf(out)) == doctest::Approx(180.0f).epsilon(0.001));
}

TEST_CASE("draw blend: a negative alpha is the older tick")
{
    BlendPose out;
    REQUIRE(blendPose(at(0.0f, 0.0f), at(10.0f, 0.0f), -0.5f, out));
    CHECK(out.pos.x == doctest::Approx(0.0f));
}
