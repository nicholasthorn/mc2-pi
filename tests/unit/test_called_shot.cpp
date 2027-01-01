// tests/unit/test_called_shot.cpp
//
// The GameRules PilotSkillWeight weighting (code/called_shot_floor.h, the
// Vulkan remaster's). The case is theirs, from tests/unit/test_gate.cpp
// ("called shot/PilotSkillWeight"); the CalledShots cases below are ours.
#include "doctest.h"

#include "called_shot_floor.h"

#include <bit>
#include <cstdint>
#include <initializer_list>

TEST_CASE("called shot/PilotSkillWeight: 100 is bit-identical, 50 and 150 scale") {
    using called_shot::weightSkill;
    for (float s : {0.0f, 1.0f, 7.3f, 60.0f, 83.7f})
        CHECK(std::bit_cast<std::uint32_t>(weightSkill(s, 100)) == std::bit_cast<std::uint32_t>(s));
    CHECK(weightSkill(80.0f, 50) == 40.0f);
    CHECK(weightSkill(60.0f, 150) == 90.0f);
    CHECK(weightSkill(40.0f, 200) == 80.0f);
    CHECK(weightSkill(80.0f, 0) == 0.0f);
    CHECK(weightSkill(70.0f, 50) < 70.0f); CHECK(weightSkill(70.0f, 150) > 70.0f);
}

TEST_CASE("called shot/Off drops the aim, Floors and Classic keep it") {
    using namespace called_shot;
    for (long location : {-1L, 0L, 3L, 7L}) {
        CHECK(aim(location, kOff) == -1);
        CHECK(aim(location, kFloors) == location);
        CHECK(aim(location, kClassic) == location);
    }
}

TEST_CASE("called shot/applyFloor lifts to the floor, never above the unaimed chance") {
    using called_shot::applyFloor;
    CHECK(applyFloor(18.0f, 60.0f, 30.0f) == 30.0f);   // lifted to the floor
    CHECK(applyFloor(6.0f, 20.0f, 30.0f) == 20.0f);    // capped by the unaimed chance
    CHECK(applyFloor(45.0f, 90.0f, 30.0f) == 45.0f);   // already above the floor
}

TEST_CASE("called shot/a mech location on a vehicle is one of its sides") {
    using called_shot::vehicleLocation;
    for (long location = -1; location < 5; ++location)
        CHECK(vehicleLocation(location, 5) == location);
    for (long location = 5; location <= 11; ++location) {
        CHECK(vehicleLocation(location, 5) >= 0);
        CHECK(vehicleLocation(location, 5) < 4);
    }
}
