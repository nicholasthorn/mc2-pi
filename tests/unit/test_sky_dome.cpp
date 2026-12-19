// The sky dome's colours and sphere (mclib/sky_dome.h).
#include "doctest.h"

#include "sky_dome.h"

#include <cmath>
#include <vector>

using namespace mc2::sky_dome;

namespace {

float elevation(glm::vec3 dir) { return std::asin(dir.z); }

bool near3(glm::vec3 a, glm::vec3 b, float eps = 1e-4f)
{
    return std::fabs(a.x - b.x) < eps && std::fabs(a.y - b.y) < eps && std::fabs(a.z - b.z) < eps;
}

}  // namespace

TEST_SUITE("SkyDome") {

TEST_CASE("meanRows averages the rows round v, top row first")
{
    // 2 x 4, RGB: rows 0..3 are red 0, 40, 80, 120
    std::vector<uint8_t> px;
    for (int r = 0; r < 4; r++)
        for (int x = 0; x < 2; x++) px.insert(px.end(), {static_cast<uint8_t>(r * 40), 10, 255});
    const glm::vec3 top = meanRows(px.data(), 2, 4, 3, 0.0f, 1);
    CHECK(top.r == doctest::Approx(0.0f));
    CHECK(top.g == doctest::Approx(10.0f / 255.0f));
    CHECK(top.b == doctest::Approx(1.0f));
    // rows 1 and 2 round the middle
    CHECK(meanRows(px.data(), 2, 4, 3, 0.5f, 2).r == doctest::Approx(60.0f / 255.0f));
    // clamped at the bottom: the last two rows
    CHECK(meanRows(px.data(), 2, 4, 3, 1.0f, 2).r == doctest::Approx(100.0f / 255.0f));
}

TEST_CASE("meanRows skips alpha and refuses what it cannot read")
{
    const uint8_t rgba[] = {255, 0, 0, 7, 0, 255, 0, 9};
    const glm::vec3 c = meanRows(rgba, 2, 1, 4, 0.0f, 3);
    CHECK(near3(c, {0.5f, 0.5f, 0.0f}));
    CHECK(near3(meanRows(nullptr, 2, 1, 4, 0.0f, 1), glm::vec3(0.0f)));
    CHECK(near3(meanRows(rgba, 2, 1, 2, 0.0f, 1), glm::vec3(0.0f)));
    CHECK(near3(meanRows(rgba, 0, 1, 4, 0.0f, 1), glm::vec3(0.0f)));
}

TEST_CASE("the zenith is darker than the horizon and leans to the fog's hue")
{
    const glm::vec3 horizon{0.8f, 0.8f, 0.8f};
    const glm::vec3 blueFog{0.2f, 0.3f, 0.6f};
    const glm::vec3 z = zenithFor(horizon, blueFog, false);
    CHECK(z.b > z.r);
    CHECK(z.r < horizon.r * 0.65f + 1e-4f);
    // night halves it
    CHECK(near3(zenithFor(horizon, blueFog, true), z * 0.5f));
    // a black fog has no hue: the horizon darkened
    CHECK(near3(zenithFor(horizon, glm::vec3(0.0f), false), horizon * 0.65f));
}

TEST_CASE("night skies by number")
{
    CHECK(isNightSky(5));
    CHECK(isNightSky(21));
    CHECK_FALSE(isNightSky(1));
    CHECK_FALSE(isNightSky(0));
}

TEST_CASE("the dome is a whole sphere of unit directions, coloured by elevation")
{
    const glm::vec3 horizon{0.7f, 0.8f, 0.9f}, zenith{0.2f, 0.3f, 0.5f}, below{0.4f, 0.4f, 0.4f};
    const int segments = 16, rings = 4;
    const std::vector<Vertex> v = build(segments, rings, horizon, zenith, below);
    // stops: nadir, skirt, horizon, cap start, rings: fans at both poles, quads between
    const size_t bands = 3 + static_cast<size_t>(rings);
    REQUIRE(v.size() == static_cast<size_t>(segments) * (2 * 3 + (bands - 2) * 6));

    bool sawNadir = false, sawZenith = false;
    for (const Vertex& x : v) {
        CHECK(glm::length(x.dir) == doctest::Approx(1.0f));
        const float e = elevation(x.dir);
        if (e < kRingBottom + kOverlap + 1e-4f) CHECK(near3(x.colour, below));
        if (std::fabs(e) < 1e-4f || (e > 0.1f && e < kRingTop - kOverlap - 1e-4f)) CHECK(near3(x.colour, horizon));
        if (x.dir.z > 0.9999f) { sawZenith = true; CHECK(near3(x.colour, zenith)); }
        if (x.dir.z < -0.9999f) sawNadir = true;
    }
    CHECK(sawNadir);
    CHECK(sawZenith);
    // the cap reaches under the ring's top, so no gap shows between them
    float lowestCapGrade = 1.0f;
    for (const Vertex& x : v)
        if (!near3(x.colour, horizon) && !near3(x.colour, below)) lowestCapGrade = std::fmin(lowestCapGrade, elevation(x.dir));
    CHECK(lowestCapGrade > kRingTop - kOverlap);
}

TEST_CASE("the dome refuses too few segments or rings")
{
    CHECK(build(2, 4, {}, {}, {}).empty());
    CHECK(build(8, 0, {}, {}, {}).empty());
}

TEST_CASE("toArgb packs an opaque colour, clamped")
{
    CHECK(toArgb({1.0f, 0.0f, 0.0f}) == 0xFFFF0000u);
    CHECK(toArgb({0.0f, 0.5f, 2.0f}) == 0xFF0080FFu);
    CHECK(toArgb({-1.0f, 0.0f, 0.0f}) == 0xFF000000u);
}

}  // TEST_SUITE
