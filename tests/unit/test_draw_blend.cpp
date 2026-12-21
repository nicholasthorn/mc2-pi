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
    std::optional<BlendPose> out;
    REQUIRE((out = blendPose(at(0.0f, 0.0f), at(10.0f, 90.0f), 0.25f)));
    CHECK(out->pos.x == doctest::Approx(2.5f));
    CHECK(yawOf(*out) == doctest::Approx(22.5f).epsilon(0.001));

    REQUIRE((out = blendPose(at(0.0f, 0.0f), at(10.0f, 90.0f), 0.0f)));
    CHECK(out->pos.x == doctest::Approx(0.0f));
    CHECK(yawOf(*out) == doctest::Approx(0.0f).epsilon(0.001));
}

TEST_CASE("draw blend: alpha 1 is the last tick's pose, drawn as it is")
{
    std::optional<BlendPose> out;
    CHECK_FALSE((out = blendPose(at(0.0f, 0.0f), at(10.0f, 0.0f), 1.0f)));
    CHECK_FALSE((out = blendPose(at(0.0f, 0.0f), at(10.0f, 0.0f), 1.5f)));
}

TEST_CASE("draw blend: a shape that kept still takes no blend")
{
    std::optional<BlendPose> out;
    CHECK_FALSE((out = blendPose(at(1.0f, 30.0f), at(1.0f, 30.0f), 0.5f)));
}

TEST_CASE("draw blend: a jump is not slid")
{
    std::optional<BlendPose> out;
    CHECK_FALSE((out = blendPose(at(0.0f, 0.0f), at(mc2::sim::kMaxBlendStep + 1.0f, 0.0f), 0.5f)));
    CHECK((out = blendPose(at(0.0f, 0.0f), at(mc2::sim::kMaxBlendStep - 1.0f, 0.0f), 0.5f)));
}

TEST_CASE("draw blend: a heading turns the shorter way round")
{
    std::optional<BlendPose> out;
    // 170 to -170 degrees is 20 degrees through 180, not 340 through 0
    REQUIRE((out = blendPose(at(0.0f, 170.0f), at(0.0f, -170.0f), 0.5f)));
    CHECK(std::fabs(yawOf(*out)) == doctest::Approx(180.0f).epsilon(0.001));
}

TEST_CASE("draw blend: a negative alpha is the older tick")
{
    std::optional<BlendPose> out;
    REQUIRE((out = blendPose(at(0.0f, 0.0f), at(10.0f, 0.0f), -0.5f)));
    CHECK(out->pos.x == doctest::Approx(0.0f));
}

namespace {

glm::mat4 nodeAt(const BlendPose& pose)
{
    return mc2::sim::poseMatrix(pose);
}

// the turn about y, whichever sign the quaternion has
float headingOf(const BlendPose& p)
{
    const glm::vec3 v = p.rot * glm::vec3(1.0f, 0.0f, 0.0f);
    return glm::degrees(std::atan2(-v.z, v.x));
}

} // namespace

TEST_CASE("draw blend: a node's place in its shape blends as the shape does")
{
    const BlendPose prev = at(0.0f, 0.0f);
    const BlendPose cur = at(4.0f, 60.0f);
    const BlendPose half = mc2::sim::nodePose(mc2::sim::blendNode(nodeAt(prev), nodeAt(cur), 0.5f));
    CHECK(half.pos.x == doctest::Approx(2.0f));
    CHECK(std::fabs(headingOf(half)) == doctest::Approx(30.0f).epsilon(0.001));

    // the round trip through the engine's rotation keeps the node's pose
    const BlendPose same = mc2::sim::nodePose(nodeAt(cur));
    CHECK(same.pos.x == doctest::Approx(4.0f));
    CHECK(std::fabs(headingOf(same)) == doctest::Approx(60.0f).epsilon(0.001));
}

TEST_CASE("draw blend: a node at the tick, one that jumped, or one that kept still is drawn as it is")
{
    const glm::mat4 cur = nodeAt(at(4.0f, 60.0f));
    CHECK(mc2::sim::blendNode(cur, cur, 0.5f) == cur);
    CHECK(mc2::sim::blendNode(nodeAt(at(0.0f, 0.0f)), cur, 1.0f) == cur);
    CHECK(mc2::sim::blendNode(nodeAt(at(-100.0f, 0.0f)), cur, 0.5f) == cur);
}

TEST_CASE("draw blend: a shot is moved back from its tick place by the part of a tick left")
{
    const glm::vec3 prev(0.0f, 0.0f, 0.0f);
    const glm::vec3 cur(300.0f, 0.0f, 0.0f);  // fast: no jump limit for shots
    CHECK(mc2::sim::blendShift(prev, cur, 0.25f).x == doctest::Approx(-225.0f));
    CHECK(mc2::sim::blendShift(prev, cur, 1.0f).x == doctest::Approx(0.0f));
    CHECK(mc2::sim::blendShift(prev, cur, -1.0f).x == doctest::Approx(0.0f));
}

TEST_CASE("draw blend: a following camera puts a shape where the frame's ticks will draw it")
{
    const glm::vec3 prev(0.0f, 0.0f, 0.0f);
    const glm::vec3 cur(2.0f, 0.0f, 0.0f);
    // a frame with no tick: where it is drawn
    CHECK(mc2::sim::followShift(prev, cur, 0.25f).x == doctest::Approx(-1.5f));
    // a frame with one tick to run: past the last tick, as it moves on
    CHECK(mc2::sim::followShift(prev, cur, 1.25f).x == doctest::Approx(0.5f));
    // a jump, or no blend: at the tick
    CHECK(mc2::sim::followShift(glm::vec3(-100.0f, 0.0f, 0.0f), cur, 0.5f).x == doctest::Approx(0.0f));
    CHECK(mc2::sim::followShift(prev, cur, -1.0f).x == doctest::Approx(0.0f));
}
