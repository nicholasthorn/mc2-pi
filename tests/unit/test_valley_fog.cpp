// Valley fog's floor, noise and amount (mclib/valley_fog.h).
#include "doctest.h"

#include "valley_fog.h"

#include <cmath>

using namespace mc2::valley_fog;
namespace gb = mc2::ground_bake;

TEST_SUITE("ValleyFog") {

TEST_CASE("only mc2_03 has valley fog among the stock missions")
{
    const auto m03 = stockSettings("mc2_03");
    REQUIRE(m03.has_value());
    CHECK(m03->thickness == doctest::Approx(220.0f));
    CHECK(m03->coverage == doctest::Approx(0.45f));
    // names come in any case, and as paths
    CHECK(stockSettings("MC2_03").has_value());
    CHECK(stockSettings("data/missions/mc2_03.fit").has_value());
    CHECK_FALSE(stockSettings("mc2_01").has_value());
    CHECK_FALSE(stockSettings("").has_value());
}

TEST_CASE("the floor is the lowest ground round each point")
{
    // a 9 x 9 field 100 wu apart: flat at 50, one pit of -30 in the middle
    gb::Field h(9, 0.0f, 0.0f, 100.0f, 50.0f);
    h.at(4, 4) = -30.0f;
    const gb::Field f = floorOf(h, 200.0f, 0);
    CHECK(f.at(4, 4) == doctest::Approx(-30.0f));
    CHECK(f.at(2, 4) == doctest::Approx(-30.0f));  // 200 wu from the pit
    CHECK(f.at(2, 2) == doctest::Approx(-30.0f));  // a square: its corner too
    CHECK(f.at(1, 4) == doctest::Approx(50.0f));   // 300 wu: out of reach
    CHECK(f.at(0, 0) == doctest::Approx(50.0f));
}

TEST_CASE("smoothing the floor keeps a flat floor flat and softens a step")
{
    gb::Field flat(6, 0.0f, 0.0f, 128.0f, 10.0f);
    const gb::Field ff = floorOf(flat, 256.0f, 2);
    for (float v : ff.v) CHECK(v == doctest::Approx(10.0f));

    gb::Field step(8, 0.0f, 0.0f, 100.0f, 100.0f);
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 4; c++) step.at(c, r) = 0.0f;
    const gb::Field s = floorOf(step, 0.0f, 1);
    CHECK(s.at(3, 4) > 0.0f);
    CHECK(s.at(3, 4) < 100.0f);
    CHECK(s.at(0, 4) == doctest::Approx(0.0f));
    CHECK(s.at(7, 4) == doctest::Approx(100.0f));
}

TEST_CASE("noise stays in 0..1, is smooth, and repeats for the same point")
{
    float lo = 1.0f, hi = 0.0f;
    for (int i = 0; i < 400; i++) {
        const float x = static_cast<float>(i) * 0.37f, y = static_cast<float>(i % 23) * 0.61f;
        const float n = noise(x, y, 2);
        lo = std::fmin(lo, n);
        hi = std::fmax(hi, n);
        CHECK(n == noise(x, y, 2));
        CHECK(std::fabs(noise(x + 0.01f, y, 1) - noise(x, y, 1)) < 0.05f);
    }
    CHECK(lo >= 0.0f);
    CHECK(hi <= 1.0f);
    CHECK(hi - lo > 0.3f);  // it varies
}

TEST_CASE("the amount: thick in the hollow, gone above the bank, none near the camera")
{
    const Settings s{220.0f, 0.0f};
    const float far = 2000.0f;
    const float low = amount(s, 2, 0.0f, 1.0f, far);
    CHECK(low > 0.5f);
    CHECK(low <= 1.0f);
    CHECK(amount(s, 2, 100.0f, 1.0f, far) < low);
    CHECK(amount(s, 2, 220.0f, 1.0f, far) == doctest::Approx(0.0f));
    CHECK(amount(s, 2, 400.0f, 1.0f, far) == doctest::Approx(0.0f));
    // below the floor counts as on it
    CHECK(amount(s, 2, -50.0f, 1.0f, far) == doctest::Approx(low));
    // builds up with range
    CHECK(amount(s, 2, 0.0f, 1.0f, 0.0f) == doctest::Approx(0.0f));
    CHECK(amount(s, 2, 0.0f, 1.0f, 400.0f) < low);
}

TEST_CASE("the amount: off, low and coverage")
{
    const Settings s{220.0f, 0.45f};
    const float far = 2000.0f;
    CHECK(amount(s, 0, 0.0f, 1.0f, far) == doctest::Approx(0.0f));
    CHECK(amount(Settings{}, 2, 0.0f, 1.0f, far) == doctest::Approx(0.0f));
    CHECK(amount(s, 1, 0.0f, 1.0f, far) == doctest::Approx(amount(s, 2, 0.0f, 1.0f, far) * 0.7f));
    // where the noise is low the bank thins by the coverage
    CHECK(amount(s, 2, 0.0f, 0.0f, far) == doctest::Approx(amount(s, 2, 0.0f, 1.0f, far) * 0.55f));
}

TEST_CASE("adding to a fog byte: clear stays clear without it, all fog stays all fog")
{
    CHECK(addToFogByte(255u, 0.0f) == 255u);
    CHECK(addToFogByte(255u, 1.0f) == 0u);
    CHECK(addToFogByte(0u, 0.5f) == 0u);
    CHECK(addToFogByte(200u, 0.5f) == 100u);
    CHECK(addToFogByte(255u, 2.0f) == 0u);
    CHECK(addToFogByte(255u, -1.0f) == 255u);
}

}  // TEST_SUITE
