// MissileModels: where each rocket of a salvo is drawn (code/missile_salvo.h).
#include "doctest.h"

#include "missile_salvo.h"

#include "math/mc2_xform.h"

#include <ostream>   // doctest prints a std::string_view through it (MSVC)
#include <vector>

namespace ms = mc2::missile_salvo;

// bit for bit (glm's vec3 == is deleted here: Stuff compared with a tolerance)
static bool same(const glm::vec3& a, const glm::vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

TEST_SUITE("MissileSalvo") {

TEST_CASE("launchers and rocket counts from the weapon's name") {
    ms::Launcher l{};
    CHECK(ms::launcherFor("LRM 20", l));
    CHECK(l == ms::Launcher::Lrm);
    CHECK(ms::launcherFor("Clan LRM 15", l));
    CHECK(l == ms::Launcher::ClanLrm);
    CHECK(ms::launcherFor("Clan Streak SRM 6", l));
    CHECK(l == ms::Launcher::ClanStreakSrm);
    CHECK(ms::launcherFor("Streak SRM 2", l));
    CHECK(l == ms::Launcher::StreakSrm);
    CHECK(ms::launcherFor("Thunderbolt", l));
    CHECK(l == ms::Launcher::Thunderbolt);
    CHECK_FALSE(ms::launcherFor("Large Laser", l));
    CHECK(ms::meshName(ms::Launcher::Srm) == "mcl_mc_srmpack");

    CHECK(ms::rocketsFor("LRM 20") == 20);
    CHECK(ms::rocketsFor("SRM6") == 6);
    CHECK(ms::rocketsFor("LRM") == 5);
    CHECK(ms::rocketsFor("MRM") == 10);
    CHECK(ms::rocketsFor("SRM") == 2);
    CHECK(ms::rocketsFor("Thunderbolt") == 1);
    // one big missile, whatever number its name carries
    CHECK(ms::rocketsFor("Thunderbolt 15") == 1);
    CHECK(ms::rocketsFor("Arrow IV 2") == 1);
    CHECK(ms::rocketsFor("LRM 40") == ms::kMaxRockets);
}

TEST_CASE("every rocket starts at the launcher and lands on the bolt") {
    ms::Flight f;
    f.launch = glm::vec3(0.0f, 0.0f, 10.0f);
    f.aim = glm::vec3(300.0f, 0.0f, 0.0f);
    f.bolt = f.aim;
    f.seed = 1234;
    f.rockets = 10;
    for (int i = 0; i < f.rockets; ++i) {
        const ms::Rocket end = ms::rocketAt(f, i, 1.0f);
        CHECK(end.launched);
        CHECK(glm::length(end.position - f.bolt) < 1e-3f);
    }
    const ms::Rocket first = ms::rocketAt(f, 0, 0.0f);
    CHECK(first.launched);
    CHECK(glm::length(first.position - f.launch) < 1e-3f);
    // a rippled launch: the last is not out yet at the start
    CHECK_FALSE(ms::rocketAt(f, 9, 0.01f).launched);
}

TEST_CASE("the same shot draws the same, another shot differently; mid-flight they fan out and rise") {
    ms::Flight f;
    f.launch = glm::vec3(0.0f);
    f.aim = glm::vec3(400.0f, 100.0f, 0.0f);
    f.rockets = 6;
    f.seed = 7;
    f.bolt = f.launch + (f.aim - f.launch) * 0.4f;
    const ms::Rocket a = ms::rocketAt(f, 2, 0.4f);
    const ms::Rocket b = ms::rocketAt(f, 2, 0.4f);
    CHECK(same(a.position, b.position));
    CHECK(a.position.z > 1.0f);
    CHECK(glm::length(a.heading) == doctest::Approx(1.0f));
    ms::Flight g = f;
    g.seed = 8;
    CHECK(!same(ms::rocketAt(g, 2, 0.4f).position, a.position));
    CHECK(!same(ms::rocketAt(f, 2, 0.4f).position, ms::rocketAt(f, 3, 0.4f).position));
}

TEST_CASE("progress along the ground, clamped") {
    ms::Flight f;
    f.launch = glm::vec3(0.0f);
    f.aim = glm::vec3(100.0f, 0.0f, 0.0f);
    f.bolt = glm::vec3(25.0f, 0.0f, 40.0f);
    CHECK(ms::progress(f) == doctest::Approx(0.25f));
    f.bolt = glm::vec3(150.0f, 0.0f, 0.0f);
    CHECK(ms::progress(f) == 1.0f);
    f.aim = f.launch;
    CHECK(ms::progress(f) == 1.0f);
}

TEST_CASE("trail looks get slimmer") {
    CHECK(ms::trailLook(0).growth > ms::trailLook(1).growth);
    CHECK(ms::trailLook(1).growth > ms::trailLook(2).growth);
    CHECK(ms::trailLook(9).growth == ms::trailLook(2).growth);
}

TEST_CASE("a trail: puffs behind the rocket, older ones bigger and fainter, none before launch") {
    ms::Flight f;
    f.launch = glm::vec3(0.0f);
    f.aim = glm::vec3(300.0f, 0.0f, 0.0f);
    f.rockets = 1;
    f.bolt = glm::vec3(150.0f, 0.0f, 0.0f);
    const ms::TrailLook look = ms::trailLook(1);
    ms::Puff puffs[64];
    const int n = ms::trailPuffs(f, 0, 0.5f, 4.0f, look, puffs, 64);
    REQUIRE(n > 2);
    // spaced by look.spacing of progress, each look.spacing * 4 s older: all younger than its life
    CHECK(static_cast<float>(n) * look.spacing * 4.0f < look.life + look.spacing * 4.0f);
    for (int k = 1; k < n; ++k) {
        CHECK(puffs[k].radius > puffs[k - 1].radius);
        CHECK(puffs[k].alpha < puffs[k - 1].alpha);
        CHECK(puffs[k].position.x < puffs[k - 1].position.x);
    }
    CHECK(ms::trailPuffs(f, 0, 0.0f, 4.0f, look, puffs, 64) == 0);
    CHECK(ms::trailPuffs(f, 0, 0.5f, 4.0f, look, puffs, 3) == 3);
    CHECK(ms::trailPuffs(f, 0, 0.5f, 4.0f, look, nullptr, 3) == 0);
}

TEST_CASE("a rack's parts: joined corners, largest first, as listed") {
    // three separate pieces: two triangles (a quad), one triangle, three triangles (a fan)
    std::vector<glm::vec3> c = {
        {10, 0, 0}, {11, 0, 0}, {10, 1, 0},          // tri 0: part B (1 triangle)
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0},             // tri 1: part A (quad)
        {20, 0, 0}, {21, 0, 0}, {20, 1, 0},          // tri 2: part C (fan)
        {1, 0, 0}, {1, 1, 0}, {0, 1, 0},             // tri 3: part A
        {20, 0, 0}, {20, 1, 0}, {19, 1, 0},          // tri 4: part C
        {20, 0, 0}, {19, 1, 0}, {19.0004f, 0, 0},    // tri 5: part C
    };
    using V = std::vector<uint32_t>;
    CHECK(ms::partTriangles(c, std::vector<int>{0}) == V{2, 4, 5});
    CHECK(ms::partTriangles(c, std::vector<int>{1}) == V{1, 3});
    CHECK(ms::partTriangles(c, std::vector<int>{2}) == V{0});
    CHECK(ms::partTriangles(c, std::vector<int>{2, 1}) == V{0, 1, 3});
    CHECK(ms::partTriangles(c, std::vector<int>{7}).empty());
    CHECK(ms::partTriangles(c, {}) == V{0, 1, 2, 3, 4, 5});
    // a gap smaller than a thousandth joins
    c[17] = glm::vec3(10.0002f, 0.0f, 0.0f);
    CHECK(ms::partTriangles(c, std::vector<int>{0}) == V{0, 2, 4, 5});
}

TEST_CASE("each launcher names its rocket's parts and a small scale") {
    for (ms::Launcher l : {ms::Launcher::Lrm, ms::Launcher::ClanLrm, ms::Launcher::Swarm, ms::Launcher::Srm,
                           ms::Launcher::StreakSrm, ms::Launcher::ClanStreakSrm}) {
        CHECK(!ms::rocketParts(l).empty());
        CHECK(ms::rocketScale(l) > 0.1f);
        CHECK(ms::rocketScale(l) < 0.3f);
    }
    CHECK(ms::rocketParts(ms::Launcher::Thunderbolt).empty());
}

TEST_CASE("the nose turns to the heading, in the engine's row-vector convention") {
    const glm::vec3 headings[] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}, {0.6f, 0.8f, 0}, {1, 1, 1},
                                  {0, 0, 1}, {0, 0, -1}, {-0.3f, 0.2f, -0.9f}};
    for (const glm::vec3& h : headings) {
        CAPTURE(h.x);
        CAPTURE(h.y);
        CAPTURE(h.z);
        const glm::quat q = ms::noseAlong(h);
        const glm::mat4 m = mc2::math::rotationMatrix(q);
        // the mesh's nose, -x, as a row vector times m
        glm::vec3 got(0.0f);
        for (int c = 0; c < 3; ++c)
            got[c] = -mc2::math::at(m, 0, c);
        const glm::vec3 n = glm::normalize(h);
        const glm::vec3 want(-n.x, n.z, n.y);
        CHECK(glm::length(got - want) < 1e-3f);
    }
}

}  // TEST_SUITE
