// tests/unit/test_world_pick.cpp
//
// world_pick: what a pointing ray meets first, of the things the game offers it.

#include "doctest.h"

#include <initializer_list>

#include "utils/world_pick.h"

using world_pick::Nearest;

namespace {

float flatGround(void*, float, float) { return 0.0f; }
float noGround(void*, float, float) { return -1.0e6f; }

// from 1000 up, straight down
const float kFrom[3] = {100.0f, 200.0f, 1000.0f};
const float kDown[3] = {0.0f, 0.0f, -1.0f};

}  // namespace

TEST_SUITE("World pick") {

TEST_CASE("open ground is picked where the ray meets it") {
    Nearest nearest(kFrom, kDown);
    nearest.ground(flatGround, nullptr);
    REQUIRE(nearest.hit().met);
    CHECK(nearest.hit().distance == doctest::Approx(1000.0f).epsilon(0.001));
    CHECK(nearest.hit().shown == nearest.hit().distance);
    CHECK(nearest.hit().point[0] == doctest::Approx(100.0f));
    CHECK(nearest.hit().point[1] == doctest::Approx(200.0f));
}

TEST_CASE("off the map there is nothing, and the pick says so") {
    Nearest nearest(kFrom, kDown);
    nearest.ground(noGround, nullptr);
    CHECK_FALSE(nearest.hit().met);
    CHECK(nearest.hit().distance == 0.0f);
}

TEST_CASE("a unit in front of the ground is picked at its centre, and the dot is level with it") {
    Nearest nearest(kFrom, kDown);
    nearest.ground(flatGround, nullptr);
    const float centre[3] = {110.0f, 200.0f, 30.0f};
    nearest.unit(centre, 36.0f);
    CHECK(nearest.hit().point[0] == 110.0f);
    CHECK(nearest.hit().point[2] == 30.0f);
    // it met the sphere, but the dot is not on its near side
    CHECK(nearest.hit().distance < 970.0f);
    CHECK(nearest.hit().shown == doctest::Approx(970.0f));
}

TEST_CASE("the nearest unit along the ray wins, in whichever order they come") {
    const float high[3] = {100.0f, 200.0f, 400.0f}, low[3] = {100.0f, 200.0f, 30.0f};
    for(bool highFirst : {true, false}) {
        CAPTURE(highFirst);
        Nearest nearest(kFrom, kDown);
        nearest.ground(flatGround, nullptr);
        nearest.unit(highFirst ? high : low, 36.0f);
        nearest.unit(highFirst ? low : high, 36.0f);
        CHECK(nearest.hit().point[2] == 400.0f);
    }
}

TEST_CASE("a wall stops the ray, unless a unit stands in front of it") {
    const float roof[3] = {90.0f, 190.0f, 100.0f};
    Nearest nearest(kFrom, kDown);
    nearest.ground(flatGround, nullptr);
    nearest.shape(850.0f, roof);
    CHECK(nearest.hit().point[0] == 90.0f);
    CHECK(nearest.hit().shown == 850.0f);
    nearest.shape(900.0f, kFrom);   // another, behind
    CHECK(nearest.hit().distance == 850.0f);
    const float copter[3] = {100.0f, 200.0f, 500.0f};
    nearest.unit(copter, 36.0f);
    CHECK(nearest.hit().point[2] == 500.0f);
}

TEST_CASE("a unit the ray misses, or behind the hand, is not picked") {
    Nearest nearest(kFrom, kDown);
    const float beside[3] = {200.0f, 200.0f, 30.0f}, behind[3] = {100.0f, 200.0f, 2000.0f};
    nearest.unit(beside, 36.0f);
    nearest.unit(behind, 36.0f);
    CHECK_FALSE(nearest.hit().met);
}

}
