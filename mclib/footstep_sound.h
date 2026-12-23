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
#include <unordered_map>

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

// When steps are heard: FootstepSound (GameOS/gameos/render_options.h), in the
// option's order. Those after Normal are on trial: played every step, all the
// time, the sound wears the player out (FOOTSTEP-SOUND.md).
enum class Style : uint8_t { Off, Quiet, Normal, CloseUp, WearsOff, CloseUpWearsOff, HeavyOnly };
inline constexpr int kStyles = 7;

// What the style makes of a step's volume, 0 to 1. worn: Habit's
float styleVolume(Style style, float tons, float cameraDistance, float worn);

// How far the player has got used to each mech's steps: 1 for the first few,
// then down to a murmur while it keeps walking. It starts again when the mech
// has stood still, or the camera moves in on it.
class Habit {
public:
    // Call once for each landing, in game ticks (30 a second), which stand
    // still in a pause; they go back when a save is loaded.
    float landed(uint32_t mech, int32_t tick, float cameraDistance);
    void clear() { mechs_.clear(); }

private:
    struct Mech {
        int32_t last = 0;
        int steps = 0;
        bool closeBy = false;
    };
    std::unordered_map<uint32_t, Mech> mechs_;
};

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
