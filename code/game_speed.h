// Game speed's keys and labels (SIM-TICK.md step 2). The button's cycle, the
// clamp and multiplayer's 1x are the remaster's (sim_speed.h); its keys stop
// at 0.5x, ours reach 0.25x as well.
#pragma once

#include <charconv>
#include <cstddef>

namespace mc2::sim {

inline constexpr float kSpeedSteps[] = {0.25f, 0.5f, 1.f, 2.f, 4.f};

// The next step up (or down) from speed, stopping at either end; the speed
// as it is in multiplayer.
inline float speedKeyStepFull(float speed, bool down, bool multiplayer)
{
    if (multiplayer)
        return speed;
    if (down)
    {
        float next = kSpeedSteps[0];
        for (float step : kSpeedSteps)
            if (step < speed)
                next = step;
        return next;
    }
    for (float step : kSpeedSteps)
        if (step > speed)
            return step;
    return kSpeedSteps[sizeof(kSpeedSteps) / sizeof(kSpeedSteps[0]) - 1];
}

// "0.25x", "1x", "4x"
template <std::size_t N>
inline void speedLabel(float speed, char (&text)[N])
{
    static_assert(N >= 16, "room for any float and the x");
    // the shortest form that reads back as speed: 0.25, 1, 1.5
    const std::to_chars_result r = std::to_chars(text, text + N - 2, speed);
    char* end = (r.ec == std::errc()) ? r.ptr : text;
    end[0] = 'x';
    end[1] = '\0';
}

} // namespace mc2::sim
