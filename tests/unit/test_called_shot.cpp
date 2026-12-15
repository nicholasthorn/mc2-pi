// tests/unit/test_called_shot.cpp
//
// The GameRules PilotSkillWeight weighting (code/called_shot_floor.h, the
// Vulkan remaster's). The case is theirs, from tests/unit/test_gate.cpp
// ("called shot/PilotSkillWeight"); the called-shot cases come with the
// called-shot rule.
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
