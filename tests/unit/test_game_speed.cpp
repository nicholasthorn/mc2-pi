// Game speed's keys and its button labels (code/game_speed.h, SIM-TICK.md
// step 2). The button's cycle and the clamps are the remaster's
// (code/sim_speed.h, tested in test_sim_tick_clock.cpp).
#include "doctest.h"

#include "../../code/game_speed.h"

#include <cstring>

TEST_CASE("game speed: the keys step over the whole range and stop at its ends") {
    using mc2::sim::speedKeyStepFull;
    CHECK(speedKeyStepFull(0.25f, false, false) == 0.5f);
    CHECK(speedKeyStepFull(0.5f, false, false) == 1.f);
    CHECK(speedKeyStepFull(1.f, false, false) == 2.f);
    CHECK(speedKeyStepFull(2.f, false, false) == 4.f);
    CHECK(speedKeyStepFull(4.f, false, false) == 4.f);

    CHECK(speedKeyStepFull(4.f, true, false) == 2.f);
    CHECK(speedKeyStepFull(2.f, true, false) == 1.f);
    CHECK(speedKeyStepFull(1.f, true, false) == 0.5f);
    CHECK(speedKeyStepFull(0.5f, true, false) == 0.25f);
    CHECK(speedKeyStepFull(0.25f, true, false) == 0.25f);
}

TEST_CASE("game speed: a speed between the steps goes to the next one") {
    using mc2::sim::speedKeyStepFull;
    // MC2_SIM_SPEED may seed any value from 0.25 to 4
    CHECK(speedKeyStepFull(1.5f, false, false) == 2.f);
    CHECK(speedKeyStepFull(1.5f, true, false) == 1.f);
    CHECK(speedKeyStepFull(0.3f, true, false) == 0.25f);
    CHECK(speedKeyStepFull(3.f, false, false) == 4.f);
}

TEST_CASE("game speed: the keys do nothing in multiplayer") {
    using mc2::sim::speedKeyStepFull;
    CHECK(speedKeyStepFull(1.f, false, true) == 1.f);
    CHECK(speedKeyStepFull(1.f, true, true) == 1.f);
}

TEST_CASE("game speed: labels") {
    char text[16];
    mc2::sim::speedLabel(1.f, text, sizeof(text));
    CHECK(std::strcmp(text, "1x") == 0);
    mc2::sim::speedLabel(0.25f, text, sizeof(text));
    CHECK(std::strcmp(text, "0.25x") == 0);
    mc2::sim::speedLabel(0.5f, text, sizeof(text));
    CHECK(std::strcmp(text, "0.5x") == 0);
    mc2::sim::speedLabel(4.f, text, sizeof(text));
    CHECK(std::strcmp(text, "4x") == 0);
    mc2::sim::speedLabel(1.5f, text, sizeof(text));
    CHECK(std::strcmp(text, "1.5x") == 0);
}
