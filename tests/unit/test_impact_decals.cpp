// Impact decals' pool, fade and art (mclib/impact_decals.h).
#include "doctest.h"

#include "impact_decals.h"

#include <cmath>
#include <set>

using namespace mc2::impact_decals;

namespace {
Impact at(float x, float y, Kind k = Kind::Ballistic, float strength = 0.0f)
{
    Impact i;
    i.x = x;
    i.y = y;
    i.kind = k;
    i.strength = strength;
    return i;
}
}  // namespace

TEST_SUITE("ImpactDecals") {

TEST_CASE("sizes and lives follow the remaster's table")
{
    CHECK(spec(Kind::Laser).length == doctest::Approx(4.5f));
    CHECK(spec(Kind::Laser).life == doctest::Approx(50.0f));
    CHECK(spec(Kind::Laser).width < 1.0f);  // a streak
    CHECK(spec(Kind::Ballistic).length == doctest::Approx(9.0f));
    CHECK(spec(Kind::Ppc).length == doctest::Approx(14.0f));
    CHECK(spec(Kind::Missile).length == doctest::Approx(15.0f));
    CHECK(spec(Kind::Missile).maxLength == doctest::Approx(22.0f));
    CHECK(spec(Kind::Blast).length == doctest::Approx(40.0f));
    CHECK(spec(Kind::Blast).maxLength == doctest::Approx(80.0f));
    CHECK(spec(Kind::Blast).life == doctest::Approx(120.0f));

    Pool p(4);
    const int weak = *p.add(at(0, 0, Kind::Missile, 0.0f), 0.0f);
    const int big = *p.add(at(500, 0, Kind::Missile, 1.0f), 0.0f);
    const int over = *p.add(at(1000, 0, Kind::Missile, 7.0f), 0.0f);  // clamped
    CHECK(p.slots()[weak].length == doctest::Approx(15.0f));
    CHECK(p.slots()[big].length == doctest::Approx(22.0f));
    CHECK(p.slots()[over].length == doctest::Approx(22.0f));
}

TEST_CASE("full for 70% of the life, then fades out; hot for the first seconds")
{
    Pool p(1);
    const Decal& d = p.slots()[static_cast<size_t>(*p.add(at(0, 0, Kind::Ballistic), 10.0f))];
    const float life = spec(Kind::Ballistic).life;
    CHECK(opacity(d, 10.0f) == doctest::Approx(1.0f));
    CHECK(opacity(d, 10.0f + 0.7f * life) == doctest::Approx(1.0f));
    CHECK(opacity(d, 10.0f + 0.85f * life) == doctest::Approx(0.5f));
    CHECK(opacity(d, 10.0f + life) == doctest::Approx(0.0f));
    CHECK(opacity(d, 10.0f + 2.0f * life) == doctest::Approx(0.0f));
    CHECK(heat(d, 10.0f) == doctest::Approx(1.0f));
    CHECK(heat(d, 10.0f + kHotSeconds) == doctest::Approx(0.0f));
    CHECK(p.live(0, 10.0f + life - 0.01f));
    CHECK_FALSE(p.live(0, 10.0f + life));
}

TEST_CASE("a new hit takes a free slot, then the one with the least life left")
{
    Pool p(3);
    const int a = *p.add(at(0, 0, Kind::Blast), 0.0f);      // 120 s: ends at 120
    const int b = *p.add(at(1000, 0, Kind::Laser), 0.0f);   // 50 s: ends at 50
    const int c = *p.add(at(2000, 0, Kind::Ppc), 0.0f);     // 60 s: ends at 60
    CHECK(std::set<int>{a, b, c}.size() == 3u);
    // full: the laser has the least life left
    const int d = *p.add(at(3000, 0, Kind::Ballistic), 10.0f);
    CHECK(d == b);
    CHECK(p.slots()[d].kind == Kind::Ballistic);
    // an expired slot counts as free, before any live one: at 61 the PPC
    // (ended at 60) and the ballistic (ended at 55) are over, the blast is not
    const int e = *p.add(at(4000, 0, Kind::Ballistic), 61.0f);
    CHECK((e == c || e == d));
    CHECK(e != a);
}

TEST_CASE("a hit near a decal of the same kind refreshes and grows it, up to 1.6 times")
{
    Pool p(8);
    const int first = *p.add(at(0, 0, Kind::Ballistic), 0.0f);
    const float len = p.slots()[first].length;
    const uint32_t gen = p.slots()[first].generation;
    // within half a radius (a quarter of the length): the same slot
    const int again = *p.add(at(len * 0.2f, 0, Kind::Ballistic), 5.0f);
    CHECK(again == first);
    CHECK(p.slots()[first].born == doctest::Approx(5.0f));
    CHECK(p.slots()[first].length > len);
    CHECK(p.slots()[first].generation != gen);
    for (int i = 0; i < 20; i++)
        p.add(at(0, 0, Kind::Ballistic), 6.0f);
    CHECK(p.slots()[first].length == doctest::Approx(len * kMaxGrow));
    // another kind there, or the same kind further off: a new decal
    CHECK(*p.add(at(0, 0, Kind::Laser), 7.0f) != first);
    CHECK(*p.add(at(len * 2.0f, 0, Kind::Ballistic), 7.0f) != first);
    // an expired decal is not refreshed
    CHECK(p.add(at(0, 0, Kind::Ballistic), 500.0f).has_value());
    CHECK(p.slots()[first].born != doctest::Approx(6.0f));
}

TEST_CASE("no capacity: nothing is kept; resize empties the ring")
{
    Pool none(0);
    CHECK_FALSE(none.add(at(0, 0), 0.0f).has_value());
    Pool p(2);
    p.add(at(0, 0), 0.0f);
    p.resize(4);
    CHECK(p.capacity() == 4);
    for (int i = 0; i < 4; i++)
        CHECK_FALSE(p.live(i, 0.0f));
}

TEST_CASE("rotation and variant come from a hash: the same hits, the same decals")
{
    Pool a(16), b(16);
    for (int i = 0; i < 10; i++) {
        a.add(at(i * 100.0f, 50.0f, Kind::Missile, 0.5f), 1.0f);
        b.add(at(i * 100.0f, 50.0f, Kind::Missile, 0.5f), 1.0f);
    }
    std::set<int> variants;
    for (int i = 0; i < 16; i++) {
        CHECK(a.slots()[i].angle == b.slots()[i].angle);
        CHECK(a.slots()[i].variant == b.slots()[i].variant);
        if (a.live(i, 1.0f)) variants.insert(a.slots()[i].variant);
    }
    CHECK(variants.size() == 2u);  // both variants turn up
    CHECK(hash(1.0f, 2.0f, 3) == hash(1.0f, 2.0f, 3));
    CHECK(hash(1.0f, 2.0f, 3) != hash(1.0f, 2.0f, 4));
}

TEST_CASE("the atlas has a mark in every decal cell and leaves the footprint row clear")
{
    const std::vector<uint32_t> img = makeAtlas();
    REQUIRE(img.size() == static_cast<size_t>(kAtlasSize) * kAtlasSize);
    const int cell = kAtlasSize / kCells;
    auto coverage = [&](int col, int row) {
        double sum = 0.0;
        for (int y = row * cell; y < (row + 1) * cell; y++)
            for (int x = col * cell; x < (col + 1) * cell; x++)
                sum += static_cast<double>(img[static_cast<size_t>(y) * kAtlasSize + static_cast<size_t>(x)] >> 24);
        return sum / (255.0 * cell * cell);
    };
    for (Kind k : {Kind::Laser, Kind::Ballistic, Kind::Ppc, Kind::Missile, Kind::Blast})
        for (int v = 0; v < 2; v++) {
            const Cell c = atlasCell(k, v);
            CHECK(c.row < kCells - 1);
            const double cov = coverage(c.col, c.row);
            CHECK(cov > 0.03);
            CHECK(cov < 0.8);
            // a clear border, so neighbours never bleed in when filtered
            CHECK((img[static_cast<size_t>(c.row * cell) * kAtlasSize + static_cast<size_t>(c.col * cell)] >> 24) == 0u);
        }
    for (int col = 0; col < kCells; col++)
        CHECK(coverage(col, kCells - 1) == doctest::Approx(0.0));
}

TEST_CASE("game events map to marks")
{
    CHECK(shotStrength(Kind::Laser, 50.0f) == 0.0f);
    CHECK(shotStrength(Kind::Missile, 3.0f) == 0.0f);
    CHECK(shotStrength(Kind::Missile, 12.0f) == doctest::Approx(1.0f));
    CHECK(shotStrength(Kind::Missile, 7.5f) == doctest::Approx(0.5f));

    CHECK(explosionMark(10.0f).kind == Kind::Missile);
    CHECK(explosionMark(19.9f).kind == Kind::Missile);
    CHECK(explosionMark(20.0f).kind == Kind::Blast);
    CHECK(explosionMark(20.0f).strength == 0.0f);
    CHECK(explosionMark(40.0f).strength == doctest::Approx(1.0f));
    CHECK(explosionMark(500.0f).strength == doctest::Approx(1.0f));

    CHECK(atOrigin(0.0f, 0.0f));
    CHECK_FALSE(atOrigin(0.0f, 1.0f));
    CHECK_FALSE(atOrigin(-3.0f, 0.0f));
}

}  // TEST_SUITE
