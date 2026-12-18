#include "doctest.h"
#include "alpha_heat.h"

#include <limits>

using namespace mc2::heat;

TEST_SUITE("AlphaHeat") {

TEST_CASE("the tick is the mission time in thirtieths of a second") {
    CHECK(ticksAt(0.0f) == 0);
    CHECK(ticksAt(-1.0f) == 0);
    CHECK(ticksAt(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(ticksAt(1.0f) == 30);
    CHECK(ticksAt(2.0f) == 60);
    CHECK(ticksAt(1.0f / 30.0f * 0.5f) == 0);
    CHECK(ticksAt(std::numeric_limits<float>::infinity()) == 1000000000000000000ull);
}

TEST_CASE("cooling over several ticks is cooling one tick at a time") {
    const Profile p;
    for (const int32_t capacity : {0, 1, 999, 30000, 47000, std::numeric_limits<int32_t>::max()})
        for (const int32_t start : {0, 1, 599, 30000, 46999})
            for (const uint64_t ticks : {0ull, 1ull, 2ull, 7ull, 600ull, 601ull, 100000ull}) {
                State stepped;
                stepped.capacity = capacity;
                stepped.heatMilli = start;
                State jumped = stepped;
                for (uint64_t t = 0; t < ticks && stepped.heatMilli > 0; ++t)
                    stepped.tick(p);
                coolFor(jumped, p, ticks);
                CHECK(jumped.heatMilli == stepped.heatMilli);
            }
}

TEST_CASE("a full mech is cold again after CoolSeconds") {
    const Profile p;     // 20 s
    State s;
    s.capacity = 30000;
    s.heatMilli = 30000;
    coolFor(s, p, ticksAt(19.0f));
    CHECK(s.heatMilli > 0);
    coolFor(s, p, ticksAt(1.0f));
    CHECK(s.heatMilli == 0);
}

TEST_CASE("component values become whole lab points") {
    CHECK(labPoints(3.9f) == 3);
    CHECK(labPoints(0.0f) == 0);
    CHECK(labPoints(-2.0f) == 0);
    CHECK(labPoints(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(labPoints(1e30f) == maxLabPoints);
}

TEST_CASE("the alpha flag travels as attack method 3") {
    CHECK(encodeMethod(0, false) == 0);
    CHECK(encodeMethod(1, false) == 1);
    CHECK(encodeMethod(2, false) == 2);
    CHECK(encodeMethod(0, true) == 3);
    CHECK_FALSE(encodeMethod(1, true));     // a DFA cannot be an alpha strike
    CHECK_FALSE(encodeMethod(3, false));
    CHECK_FALSE(encodeMethod(-1, false));
    for (int32_t m = 0; m < 3; ++m) {
        const DecodedMethod d = decodeMethod(*encodeMethod(m, false));
        CHECK(d.method == m);
        CHECK_FALSE(d.alpha);
    }
    const DecodedMethod alpha = decodeMethod(3);
    CHECK(alpha.method == 0);
    CHECK(alpha.alpha);
}

}
