// mclib/footstep_sound.h
//
// Footstep sounds (planning/future-features/FOOTSTEP-SOUND.md): which
// recording a landing foot plays, how loud and at what pitch, and which of
// the few footstep voices it takes. Pure: no mixer, no camera, no game state;
// mclib/footsteps.cpp has those.
//
// Variation comes from a hash, never the game's random numbers, so a
// -deterministic run and a multiplayer battle play out the same.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace mc2::footstep_sound {

// What the foot lands on. Passed through; no effect on the sound yet (step 2)
enum class Ground : uint8_t { Soft, Hard, Rock, Paved, Water };
const char* groundName(Ground g);

struct Footfall {
    float tons = 0.0f;
    bool running = false;
    Ground ground = Ground::Hard;
    float cameraDistance = 0.0f;  // world units
    uint32_t seed = 0;            // seedOf()
};

// The recordings, as sound slots (mclib/sounds.h: FOOTFALL_SMALL and
// MECH_FALL_SOUND; both hold footsteps in every sound.pak checked)
inline constexpr int kSlotStep = 13;
inline constexpr int kSlotHeavyStep = 29;

struct Voice {
    int slot = kSlotStep;
    float volume = 0.0f;  // of the SFX volume; a running assault mech goes over 1
    float pitch = 1.0f;   // 1 as recorded
};

// The sound of a landing; none at or beyond the weight's reach.
std::optional<Voice> voiceFor(const Footfall& step);

// How long it plays at its pitch, in seconds
float lengthOf(const Voice& v);

// Variation for one mech's nth step
uint32_t seedOf(uint32_t mech, uint32_t step);

// FootstepSound (GameOS/gameos/render_options.h): 0 off, 1 quiet, 2 normal
float volumeForOption(int option);

// The footstep voices. At most kPlaying sound at once; each has a channel of
// its own, and there are as many again so that a voice can fade out while its
// successor starts.
inline constexpr int kPlaying = 4;
inline constexpr int kChannels = 2 * kPlaying;
// landings this close together (seconds) share one voice, the loudest: a
// lance in step is not a machine gun
inline constexpr double kTogether = 0.060;

class Voices {
public:
    enum class Result : uint8_t { Plays, Shared, Full };
    struct Choice {
        Result result = Result::Full;
        int channel = -1;   // 0 to kChannels - 1 when it plays
        uint32_t fade = 0;  // a bit for each channel to fade out
    };
    // now in seconds of real time, which never goes back
    Choice add(uint32_t mech, const Voice& v, double now);
    int playing(double now) const;
    void clear() { slots_ = {}; }

private:
    struct Slot {
        uint32_t mech = 0;
        float volume = 0.0f;
        double started = 0.0;
        double ends = 0.0;
    };
    static bool live(const Slot& s, double now) { return now < s.ends; }
    static float loudness(const Slot& s, double now);

    std::array<Slot, kChannels> slots_{};
};

}  // namespace mc2::footstep_sound
