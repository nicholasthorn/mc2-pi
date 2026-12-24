// The ground bake's arithmetic (mclib/ground_bake.h): terrain-shape AO, relief
// and object shadows, the light multiplier, building-base AO and packing.
#include "doctest.h"

#include "ground_bake.h"

#include <cmath>


using namespace mc2::ground_bake;

namespace {

// A field of heights h(x, y) over side x side samples, step wu apart, north-west corner at (0, 0).
template <typename F>
Field heights(int side, float step, F h)
{
    Field f(side, 0.0f, 0.0f, step, 0.0f);
    for (int r = 0; r < side; r++)
        for (int c = 0; c < side; c++) {
            const glm::vec2 p = f.world(c, r);
            f.at(c, r) = h(p.x, p.y);
        }
    return f;
}

glm::vec3 sunFrom(float azimuthDeg, float elevationDeg)
{
    const float az = azimuthDeg * 3.14159265f / 180.0f;
    const float el = elevationDeg * 3.14159265f / 180.0f;
    return {std::cos(el) * std::cos(az), std::cos(el) * std::sin(az), std::sin(el)};
}

}  // namespace

TEST_SUITE("GroundBake") {

TEST_CASE("a field samples bilinearly and clamps at its edges") {
    Field f(2, 100.0f, 50.0f, 10.0f, 0.0f);
    f.at(0, 0) = 0.0f;
    f.at(1, 0) = 10.0f;
    f.at(0, 1) = 20.0f;
    f.at(1, 1) = 30.0f;
    CHECK(f.world(1, 1).x == doctest::Approx(110.0f));
    CHECK(f.world(1, 1).y == doctest::Approx(40.0f));
    CHECK(f.sample(105.0f, 50.0f) == doctest::Approx(5.0f));
    CHECK(f.sample(105.0f, 45.0f) == doctest::Approx(15.0f));
    CHECK(f.sample(0.0f, 1000.0f) == doctest::Approx(0.0f));
    CHECK(f.sample(1000.0f, -1000.0f) == doctest::Approx(30.0f));
}

TEST_CASE("rectOf clips a world box to the field's samples") {
    Field f(10, 0.0f, 0.0f, 10.0f, 0.0f);
    const Rect r = rectOf(f, 15.0f, -35.0f, 42.0f, -5.0f);
    CHECK(r.c0 == 2);
    CHECK(r.c1 == 5);
    CHECK(r.r0 == 1);
    CHECK(r.r1 == 4);
    CHECK(rectOf(f, 500.0f, 0.0f, 600.0f, 10.0f).empty());
    const Rect all = rectOf(f, -1000.0f, -1000.0f, 1000.0f, 1000.0f);
    CHECK(all.c0 == 0);
    CHECK(all.c1 == 10);
    CHECK(all.r1 == 10);
}

TEST_CASE("the normal of a plane tilted up to the east points west") {
    const Field f = heights(8, 10.0f, [](float x, float) { return 0.5f * x; });
    const glm::vec3 n = normalAt(f, 35.0f, -35.0f);
    CHECK(n.x == doctest::Approx(-0.5f / std::sqrt(1.25f)).epsilon(0.001));
    CHECK(n.y == doctest::Approx(0.0f));
    CHECK(n.z == doctest::Approx(1.0f / std::sqrt(1.25f)).epsilon(0.001));
}

TEST_CASE("shape AO: open on planes, dark in a bowl, light on a ridge") {
    const Field flat = heights(40, 128.0f, [](float, float) { return 0.0f; });
    const Field tilted = heights(40, 128.0f, [](float x, float y) { return 0.2f * x - 0.1f * y; });
    const Field aoFlat = shapeAo(flat);
    const Field aoTilted = shapeAo(tilted);
    CHECK(aoFlat.at(20, 20) == doctest::Approx(1.0f));
    CHECK(aoTilted.at(20, 20) == doctest::Approx(1.0f).epsilon(0.001));

    // a bowl 1000 wu deep: its floor sees a horizon all round
    const float cx = 20.0f * 128.0f, cy = -20.0f * 128.0f;
    const Field bowl = heights(40, 128.0f, [&](float x, float y) {
        const float d = std::hypot(x - cx, y - cy);
        return std::min(d, 1500.0f) * 0.6f;
    });
    const float floorAo = shapeAo(bowl).at(20, 20);
    CHECK(floorAo < 0.75f);
    CHECK(floorAo > 0.0f);

    // a ridge's crest sees nothing above it
    const Field ridge = heights(40, 128.0f, [&](float x, float) { return 800.0f - std::fabs(x - cx) * 0.5f; });
    CHECK(shapeAo(ridge).at(20, 20) == doctest::Approx(1.0f));
}

TEST_CASE("relief shadow: ground behind a wall is dark, in front of it lit") {
    // a wall 300 wu high, 64 wu thick, running north-south at x = 1000
    const Field f = heights(40, 32.0f, [](float x, float) { return std::fabs(x - 1000.0f) < 32.0f ? 300.0f : 0.0f; });
    const glm::vec3 sun = sunFrom(0.0f, 30.0f);  // from the east, 30 degrees up
    const float soft = 0.02f;
    // west of the wall, closer than 300 / tan(30) = 520 wu: in its shadow
    CHECK(reliefVisibility(f, 800.0f, -600.0f, sun, soft) == doctest::Approx(0.0f));
    // further west than the shadow reaches
    CHECK(reliefVisibility(f, 300.0f, -600.0f, glm::normalize(sunFrom(0.0f, 50.0f)), soft) == doctest::Approx(1.0f));
    // east of the wall, facing the sun
    CHECK(reliefVisibility(f, 1150.0f, -600.0f, sun, soft) == doctest::Approx(1.0f));
    // the sun from the west lights the west side
    CHECK(reliefVisibility(f, 800.0f, -600.0f, sunFrom(180.0f, 30.0f), soft) == doctest::Approx(1.0f));
}

TEST_CASE("the shadow multiplier leaves the ambient share") {
    const glm::vec3 up(0.0f, 0.0f, 1.0f);
    const glm::vec3 overhead(0.0f, 0.0f, 1.0f);
    // ambient 0.75, sun 1: light 1.75 lit, 0.75 in shade
    CHECK(shadowMultiplier(up, overhead, 1.0f, 0.75f) == doctest::Approx(0.75f / 1.75f).epsilon(0.001));
    // a strong ambient: shade is light already
    CHECK(shadowMultiplier(up, overhead, 0.2f, 0.8f) == doctest::Approx(0.8f));
    // floored
    CHECK(shadowMultiplier(up, overhead, 1.0f, 0.05f) == doctest::Approx(kShadowFloor));
    // a slope turned away from the sun has no sun share to lose
    CHECK(shadowMultiplier(up, glm::vec3(1.0f, 0.0f, 0.0f), 1.0f, 0.3f) == doctest::Approx(1.0f));
    CHECK(shadowMultiplier(up, overhead, 0.0f, 0.0f) == doctest::Approx(1.0f));
}

TEST_CASE("a long shadow fades with the ground it covers") {
    const glm::vec3 high = sunFrom(0.0f, 60.0f);
    const glm::vec3 low = sunFrom(0.0f, 10.0f);
    CHECK(longShadowOpacity(0.0f, high) == doctest::Approx(1.0f));
    CHECK(longShadowOpacity(40.0f, high) > 0.9f);
    CHECK(longShadowOpacity(200.0f, low) == doctest::Approx(1.0f - kLongShadowFade));
    CHECK(longShadowOpacity(40.0f, low) < longShadowOpacity(40.0f, high));
}

TEST_CASE("a box's shadow falls away from the sun and as long as it should") {
    // a 20 wu square post 100 wu high at (500, -500), sun from the east at 45 degrees:
    // its shadow is 100 wu long, to the west
    Field cover(100, 0.0f, 0.0f, 10.0f, 0.0f);
    const glm::vec3 sun = sunFrom(0.0f, 45.0f);
    const glm::vec3 a(490.0f, -490.0f, 0.0f), b(510.0f, -490.0f, 0.0f), c(510.0f, -510.0f, 0.0f), d(490.0f, -510.0f, 0.0f);
    const glm::vec3 up(0.0f, 0.0f, 100.0f);
    // the four sides and the top
    const glm::vec3 corners[4] = {a, b, c, d};
    for (int i = 0; i < 4; i++) {
        const glm::vec3 p = corners[i], q = corners[(i + 1) % 4];
        rasterShadow(cover, p, q, q + up, sun, 0.0f, 1.0f);
        rasterShadow(cover, p, q + up, p + up, sun, 0.0f, 1.0f);
    }
    rasterShadow(cover, a + up, b + up, c + up, sun, 0.0f, 1.0f);
    rasterShadow(cover, a + up, c + up, d + up, sun, 0.0f, 1.0f);

    CHECK(cover.sample(450.0f, -500.0f) == doctest::Approx(1.0f));   // west, inside
    CHECK(cover.sample(405.0f, -500.0f) == doctest::Approx(1.0f));   // near the tip
    CHECK(cover.sample(370.0f, -500.0f) == doctest::Approx(0.0f));   // past the tip
    CHECK(cover.sample(560.0f, -500.0f) == doctest::Approx(0.0f));   // east, the sunny side
    CHECK(cover.sample(450.0f, -540.0f) == doctest::Approx(0.0f));   // beside it

    // no sun, no shadow
    Field none(10, 0.0f, 0.0f, 10.0f, 0.0f);
    CHECK(rasterShadow(none, a, b, b + up, sunFrom(0.0f, -5.0f), 0.0f, 1.0f).empty());
}

TEST_CASE("coverage keeps the darkest caster") {
    Field cover(20, 0.0f, 0.0f, 10.0f, 0.0f);
    const glm::vec3 overhead(0.0f, 0.0f, 1.0f);
    rasterShadow(cover, {20, -20, 50}, {150, -20, 50}, {20, -150, 50}, overhead, 0.0f, 0.6f);
    rasterShadow(cover, {20, -20, 50}, {150, -20, 50}, {20, -150, 50}, overhead, 0.0f, 0.3f);
    CHECK(cover.sample(50.0f, -50.0f) == doctest::Approx(0.6f));
}

TEST_CASE("the tent blur softens an edge and keeps flat areas") {
    Field f(20, 0.0f, 0.0f, 1.0f, 0.0f);
    for (int r = 0; r < 20; r++)
        for (int c = 10; c < 20; c++) f.at(c, r) = 1.0f;
    const Field before = f;
    Field scratch = f;
    tentBlur(before, f, scratch, 2, Rect{0, 0, 20, 20});
    CHECK(f.at(2, 10) == doctest::Approx(0.0f));
    CHECK(f.at(17, 10) == doctest::Approx(1.0f));
    CHECK(f.at(9, 10) > 0.0f);
    CHECK(f.at(10, 10) < 1.0f);
    CHECK(f.at(9, 10) + f.at(10, 10) == doctest::Approx(1.0f));
    // outside the rect nothing changes
    Field g = before;
    tentBlur(before, g, scratch, 2, Rect{0, 0, 5, 5});
    CHECK(g.at(9, 10) == doctest::Approx(0.0f));
}

TEST_CASE("threads do not change a bit of the AO or the blur") {
    const Field hills = heights(97, 128.0f, [](float x, float y) {
        return 300.0f * std::sin(x * 0.0031f) * std::cos(y * 0.0047f) + 0.05f * x;
    });
    const Field alone = shapeAo(hills);
    CHECK(shapeAo(hills, 4).v == alone.v);

    Field scratch = hills;
    for (const Rect rect : {Rect{0, 0, 97, 97}, Rect{13, 40, 61, 90}}) {
        Field one = hills, shared = hills;
        tentBlur(hills, one, scratch, 3, rect);
        tentBlur(hills, shared, scratch, 3, rect, 4);
        CHECK(shared.v == one.v);
    }
}

TEST_CASE("building-base AO: dark at the foot, fading out, nothing underneath") {
    Field ao(60, 0.0f, 0.0f, 2.0f, 1.0f);
    Footprint fp;
    fp.centre = {60.0f, -60.0f};
    fp.half = {10.0f, 20.0f};
    fp.yaw = 0.0f;
    fp.width = 16.0f;
    fp.strength = 0.4f;
    footprintAo(ao, fp);
    CHECK(ao.sample(60.0f, -60.0f) == doctest::Approx(0.6f));        // under it
    CHECK(ao.sample(70.0f, -60.0f) == doctest::Approx(0.6f));        // at the east wall
    CHECK(ao.sample(76.0f, -60.0f) == doctest::Approx(1.0f - 0.4f * 0.625f * 0.625f));
    CHECK(ao.sample(78.0f, -60.0f) > ao.sample(72.0f, -60.0f));        // lighter further out
    CHECK(ao.sample(95.0f, -60.0f) == doctest::Approx(1.0f));        // past the width
    CHECK(ao.sample(60.0f, -86.0f) < 1.0f);                           // the long side reaches 20 + 16

    // turned a quarter, the long side lies east-west
    Field turned(60, 0.0f, 0.0f, 2.0f, 1.0f);
    fp.yaw = 1.5707963f;
    footprintAo(turned, fp);
    CHECK(turned.sample(60.0f, -86.0f) == doctest::Approx(1.0f));
    CHECK(turned.sample(78.0f, -60.0f) == doctest::Approx(0.6f));    // under it now
}

TEST_CASE("texels pack and the depth comes back") {
    const Texel t = packTexel(1.0f, 0.5f, 0.0f, 10.0f);
    CHECK(t.r == 255);
    CHECK(t.g == 128);
    CHECK(t.b == 0);
    CHECK(unpackDepth(t.a) == doctest::Approx(10.0f));
    CHECK(unpackDepth(packTexel(1, 1, 1, -3.0f).a) == doctest::Approx(-3.0f));
    CHECK(unpackDepth(packTexel(1, 1, 1, 1000.0f).a) == doctest::Approx(127.0f * kDepthStep));
    CHECK(unpackDepth(packTexel(1, 1, 1, -1000.0f).a) == doctest::Approx(-128.0f * kDepthStep));
    CHECK(packTexel(2.0f, -1.0f, 0.5f, 0.0f).r == 255);
    CHECK(packTexel(2.0f, -1.0f, 0.5f, 0.0f).g == 0);
}


TEST_CASE("a caster thinner than a sample covers its share of it")
{
    // samples 8 wu apart, centres at 4, 12, ... east and -4, -12, ... south
    Field cover(4, 4.0f, -4.0f, 8.0f, 0.0f);
    const Rect all{0, 0, 4, 4};
    Field fine = finer(cover, all, 4);
    CHECK(fine.side == 16);
    CHECK(fine.step == doctest::Approx(2.0f));
    CHECK(fine.world(0, 0).x == doctest::Approx(1.0f));
    CHECK(fine.world(0, 0).y == doctest::Approx(-1.0f));
    // a strip 2 wu wide along x = 9.5 .. 11.5, the whole height, flat on the
    // ground: it misses every sample centre and holds one of column 1's four
    // points across (x = 9, 11, 13, 15), a quarter, which reads as a half
    const glm::vec3 up(0.0f, 0.0f, 1.0f);
    rasterShadow(fine, {9.5f, 0.0f, 0.0f}, {11.5f, 0.0f, 0.0f}, {11.5f, -32.0f, 0.0f}, up, 0.0f, 1.0f);
    rasterShadow(fine, {9.5f, 0.0f, 0.0f}, {11.5f, -32.0f, 0.0f}, {9.5f, -32.0f, 0.0f}, up, 0.0f, 1.0f);
    cover.at(3, 3) = 0.7f;
    meanInto(cover, fine, all, 4);
    for (int r = 0; r < 4; r++) {
        CHECK(cover.at(0, r) == doctest::Approx(0.0f));
        CHECK(cover.at(1, r) == doctest::Approx(0.5f));
        CHECK(cover.at(2, r) == doctest::Approx(0.0f));
    }
    CHECK(cover.at(3, 3) == doctest::Approx(0.7f));  // keeps the larger
}

}  // TEST_SUITE
