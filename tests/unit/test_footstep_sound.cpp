// Footstep sounds: weight, distance, variation and the voice limit
// (mclib/footstep_sound.h).
#include "doctest.h"

#include "footstep_sound.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <set>

namespace fs = mc2::footstep_sound;
using Result = fs::Voices::Result;
using fs::Style;

namespace {

fs::Footfall step(float tons, float distance = 0.0f, uint32_t seed = 0x80008000u)
{
    fs::Footfall f;
    f.tons = tons;
    f.cameraDistance = distance;
    f.seed = seed;
    return f;
}

// how far a weight is heard, to 10 world units
float reachOf(float tons)
{
    float d = 0.0f;
    while (fs::voiceFor(step(tons, d)))
        d += 10.0f;
    return d;
}

fs::Voice voice(float volume, int slot = fs::kSlotHeavyStep) { return {slot, volume, 1.0f}; }

}  // namespace

TEST_SUITE("FootstepSound") {

TEST_CASE("heavier is never quieter, shorter reaching or, on one recording, higher") {
    float reach = 0.0f;
    fs::Voice last = *fs::voiceFor(step(10.0f));
    for (float tons = 10.0f; tons <= 120.0f; tons += 2.5f) {
        CAPTURE(tons);
        const fs::Voice v = *fs::voiceFor(step(tons));
        CHECK(v.volume >= last.volume);
        CHECK(v.slot >= last.slot);
        if (v.slot == last.slot) CHECK(v.pitch <= last.pitch);
        const float r = reachOf(tons);
        CHECK(r >= reach);
        reach = r;
        last = v;
    }
    CHECK(fs::voiceFor(step(75.0f))->slot == fs::kSlotStep);
    CHECK(fs::voiceFor(step(80.0f))->slot == fs::kSlotHeavyStep);
    // not a copy of each other within a class
    CHECK(fs::voiceFor(step(70.0f))->pitch < fs::voiceFor(step(60.0f))->pitch);
}

TEST_CASE("quieter with distance, quickly at first, and silent at the reach and beyond") {
    // near is where the stock camera is at its lowest, not zero
    CHECK(fs::voiceFor(step(100.0f, 500.0f))->volume == fs::voiceFor(step(100.0f))->volume);
    CHECK(fs::voiceFor(step(20.0f, 600.0f))->volume > 0.5f * fs::voiceFor(step(20.0f))->volume);
    float last = fs::voiceFor(step(100.0f))->volume;
    for (float d = 600.0f; d < 2500.0f; d += 100.0f) {
        const auto v = fs::voiceFor(step(100.0f, d));
        REQUIRE(v);
        CHECK(v->volume < last);
        CHECK(v->volume > 0.0f);
        last = v->volume;
    }
    CHECK_FALSE(fs::voiceFor(step(100.0f, 2500.0f)));
    CHECK_FALSE(fs::voiceFor(step(100.0f, 1e9f)));
    CHECK_FALSE(fs::voiceFor(step(20.0f, 900.0f)));
    CHECK(fs::voiceFor(step(100.0f, 1250.0f))->volume < 0.5f * fs::voiceFor(step(100.0f))->volume);
}

TEST_CASE("running is louder, at the same pitch") {
    fs::Footfall f = step(50.0f);
    const fs::Voice walk = *fs::voiceFor(f);
    f.running = true;
    const fs::Voice run = *fs::voiceFor(f);
    CHECK(run.volume == doctest::Approx(walk.volume * 1.15f));
    CHECK(run.pitch == walk.pitch);
}

TEST_CASE("odd weights and distances") {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const fs::Voice lightest = *fs::voiceFor(step(20.0f));
    for (float tons : {0.0f, -5.0f, 5.0f, nan}) {
        const auto v = fs::voiceFor(step(tons));
        REQUIRE(v);
        CHECK(v->pitch == lightest.pitch);
        CHECK(v->volume == lightest.volume);
    }
    CHECK(fs::voiceFor(step(300.0f))->pitch == fs::voiceFor(step(100.0f))->pitch);
    CHECK(fs::voiceFor(step(50.0f, -10.0f))->volume == fs::voiceFor(step(50.0f))->volume);
    CHECK_FALSE(fs::voiceFor(step(50.0f, nan)));
}

TEST_CASE("variation: the same seed gives the same voice, and it stays small") {
    std::set<float> pitches;
    for (uint32_t n = 0; n < 200; n++) {
        const uint32_t seed = fs::seedOf(7, n);
        CHECK(seed == fs::seedOf(7, n));
        const fs::Voice v = *fs::voiceFor(step(55.0f, 0.0f, seed));
        CHECK(v.pitch >= 0.96f - 1e-4f);
        CHECK(v.pitch <= 1.04f + 1e-4f);
        CHECK(v.volume >= 0.55f * 0.9f - 1e-4f);
        CHECK(v.volume <= 0.55f * 1.1f + 1e-4f);
        pitches.insert(v.pitch);
    }
    CHECK(pitches.size() > 150);
    CHECK(fs::seedOf(7, 1) != fs::seedOf(8, 1));
}

TEST_CASE("the ground has no effect yet") {
    fs::Footfall f = step(50.0f, 100.0f);
    const fs::Voice hard = *fs::voiceFor(f);
    f.ground = fs::Ground::Water;
    CHECK(fs::voiceFor(f)->volume == hard.volume);
    CHECK(fs::voiceFor(f)->pitch == hard.pitch);
}

TEST_CASE("styles: off, quiet and normal are the same for every step") {
    for (float tons : {20.0f, 100.0f})
        for (float d : {0.0f, 2000.0f})
            for (float worn : {0.1f, 1.0f}) {
                CHECK(fs::styleVolume(Style::Off, tons, d, worn) == 0.0f);
                CHECK(fs::styleVolume(Style::Quiet, tons, d, worn) == 0.5f);
                CHECK(fs::styleVolume(Style::Normal, tons, d, worn) == 1.0f);
            }
    CHECK(static_cast<int>(Style::Normal) == 2);  // as saved in options.cfg
    CHECK(static_cast<int>(Style::HeavyOnly) == fs::kStyles - 1);
}

TEST_CASE("close-up: full with the camera right down, silent where a mission starts it") {
    CHECK(fs::styleVolume(Style::CloseUp, 100.0f, 560.0f, 0.1f) == 1.0f);
    CHECK(fs::styleVolume(Style::CloseUp, 100.0f, 1200.0f, 1.0f) == 0.0f);
    CHECK(fs::styleVolume(Style::CloseUp, 100.0f, 1000.0f, 1.0f) == 0.0f);
    float last = 1.0f;
    for (float d = 600.0f; d <= 1000.0f; d += 10.0f) {
        const float v = fs::styleVolume(Style::CloseUp, 100.0f, d, 1.0f);
        CHECK(v <= last);
        CHECK(last - v < 0.05f);  // no sudden cut
        last = v;
    }
}

TEST_CASE("wears off, alone and with close-up; heavies only") {
    CHECK(fs::styleVolume(Style::WearsOff, 50.0f, 2000.0f, 0.3f) == 0.3f);
    CHECK(fs::styleVolume(Style::CloseUpWearsOff, 50.0f, 560.0f, 0.3f) == 0.3f);
    CHECK(fs::styleVolume(Style::CloseUpWearsOff, 50.0f, 1200.0f, 1.0f) == 0.0f);
    CHECK(fs::styleVolume(Style::HeavyOnly, 55.0f, 0.0f, 1.0f) == 0.0f);
    CHECK(fs::styleVolume(Style::HeavyOnly, 60.0f, 0.0f, 0.1f) == 1.0f);
}

TEST_CASE("habit: the first steps are clear, then a long walk fades to a murmur") {
    fs::Habit habit;
    float last = 1.0f;
    int32_t tick = 100;
    for (int n = 0; n < 200; n++, tick += 13) {
        const float w = habit.landed(1, tick, 1200.0f);
        CHECK(w <= last);
        if (n < 6) CHECK(w == 1.0f);
        if (n == 6) CHECK(w < 1.0f);
        if (n > 20) CHECK(w == doctest::Approx(0.12f));
        last = w;
    }
    CHECK(habit.landed(2, tick, 1200.0f) == 1.0f);           // another mech is new
    CHECK(habit.landed(1, tick + 40, 1200.0f) < 0.2f);       // a slow stride is no stop
    CHECK(habit.landed(1, tick + 200, 1200.0f) == 1.0f);     // it stood still
}

TEST_CASE("habit: starts again when the camera moves in, once, and after a load") {
    fs::Habit habit;
    int32_t tick = 0;
    const auto walk = [&](int steps, float distance) {
        float w = 0.0f;
        for (int i = 0; i < steps; i++) w = habit.landed(1, tick += 13, distance);
        return w;
    };
    CHECK(walk(50, 1200.0f) < 0.2f);
    CHECK(walk(1, 700.0f) == 1.0f);
    CHECK(walk(50, 700.0f) < 0.2f);
    CHECK(walk(1, 800.0f) < 0.2f);  // hovering about the line
    CHECK(walk(1, 700.0f) < 0.2f);
    CHECK(walk(1, 1000.0f) < 0.2f);
    CHECK(walk(1, 700.0f) == 1.0f);
    CHECK(walk(50, 700.0f) < 0.2f);
    tick = 5;
    CHECK(walk(1, 700.0f) == 1.0f);
}

TEST_CASE("landings close together share one voice, the loudest") {
    fs::Voices voices;
    const auto first = voices.add(1, voice(0.5f), 10.0);
    CHECK(first.result == Result::Plays);
    CHECK(voices.add(2, voice(0.4f), 10.03).result == Result::Shared);
    CHECK(voices.add(3, voice(0.5f), 10.03).result == Result::Shared);
    const auto louder = voices.add(4, voice(0.9f), 10.05);
    CHECK(louder.result == Result::Plays);
    CHECK(louder.fade == 1u << first.channel);
    CHECK(louder.channel != first.channel);
    CHECK(voices.playing(10.05) == 1);
    CHECK(voices.add(5, voice(0.1f), 10.12).result == Result::Plays);
    CHECK(voices.playing(10.12) == 2);
}

TEST_CASE("a mech's next step fades its last one") {
    fs::Voices voices;
    const auto a = voices.add(1, voice(1.0f), 0.0);
    const auto other = voices.add(2, voice(1.0f), 0.1);
    const auto b = voices.add(1, voice(0.2f), 0.5);
    CHECK(b.result == Result::Plays);
    CHECK(b.fade == 1u << a.channel);
    CHECK(b.channel != a.channel);
    CHECK(b.channel != other.channel);
    CHECK(voices.playing(0.5) == 2);
}

TEST_CASE("at most four play: a louder step takes the quietest's place, a quieter one is dropped") {
    fs::Voices voices;
    const float volumes[] = {0.9f, 0.3f, 0.8f, 0.7f};
    int channels[4];
    for (int i = 0; i < 4; i++) {
        const auto c = voices.add(static_cast<uint32_t>(i), voice(volumes[i]), i * 0.07);
        REQUIRE(c.result == Result::Plays);
        channels[i] = c.channel;
    }
    const auto quiet = voices.add(10, voice(0.1f), 0.3);
    CHECK(quiet.result == Result::Full);
    CHECK(quiet.fade == 0);
    CHECK(quiet.channel == -1);
    const auto loud = voices.add(11, voice(0.6f), 0.3);
    CHECK(loud.result == Result::Plays);
    CHECK(loud.fade == 1u << channels[1]);
    CHECK(voices.playing(0.3) == fs::kPlaying);
}

TEST_CASE("a long tail gives way to a new, lighter step") {
    fs::Voices voices;
    for (uint32_t i = 0; i < 4; i++)
        REQUIRE(voices.add(i, voice(1.0f), i * 0.07).result == Result::Plays);
    CHECK(voices.add(9, voice(0.3f), 0.35).result == Result::Full);
    CHECK(voices.add(9, voice(0.3f), 1.5).result == Result::Plays);
}

TEST_CASE("voices end, and a company running never has more than four, on channels that are free") {
    fs::Voices voices;
    CHECK(voices.add(1, voice(0.5f, fs::kSlotStep), 0.0).result == Result::Plays);
    CHECK(voices.playing(0.4) == 1);
    CHECK(voices.playing(0.5) == 0);

    double fadedAt[fs::kChannels];
    for (double& t : fadedAt) t = -1.0;
    for (uint32_t n = 0; n < 2000; n++) {
        const double now = 1.0 + n * 0.031;
        const float volume = 0.2f + 0.1f * static_cast<float>(fs::seedOf(3, n) % 9);
        const auto c = voices.add(n % 12, voice(volume), now);
        CHECK(voices.playing(now) <= fs::kPlaying);
        if (c.result != Result::Plays) continue;
        REQUIRE(c.channel >= 0);
        REQUIRE(c.channel < fs::kChannels);
        CHECK((c.fade & (1u << c.channel)) == 0);
        CHECK(now - fadedAt[c.channel] > 0.04);  // its fade is over (footsteps.cpp)
        for (int i = 0; i < fs::kChannels; i++)
            if (c.fade & (1u << i)) fadedAt[i] = now;
    }
}

}
