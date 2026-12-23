// mclib/footstep_sound.cpp: see footstep_sound.h.
#include "footstep_sound.h"

#include "ground_scatter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace mc2::footstep_sound {
namespace {

// First guesses, to be tuned by ear (FOOTSTEP-SOUND.md). Pitch falls from
// first to last across the class's weights; reach is in world units.
struct WeightClass {
    float lightest, heaviest;  // the class starts at its lightest
    int slot;
    float pitchLightest, pitchHeaviest;
    float volume;
    float reach;
};
constexpr std::array<WeightClass, 4> kClasses{{
    {20.0f, 35.0f, kSlotStep, 1.35f, 1.15f, 0.35f, 900.0f},
    {40.0f, 55.0f, kSlotStep, 1.10f, 1.00f, 0.55f, 1300.0f},
    {60.0f, 75.0f, kSlotStep, 0.95f, 0.85f, 0.75f, 1800.0f},
    {80.0f, 100.0f, kSlotHeavyStep, 1.05f, 0.90f, 1.00f, 2500.0f},
}};
// as loud as it gets this near: the stock camera comes no lower than 560
constexpr float kNear = 500.0f;
constexpr float kRunning = 1.15f;
constexpr float kPitchSpread = 0.04f;
constexpr float kVolumeSpread = 0.10f;
// a voice counts for half as much after this long: a heavy step's tail gives
// way to a new, lighter step
constexpr double kHalfLife = 0.4;

// The styles. The camera starts a mission about 1200 up and comes down to 560:
// a close-up is a camera brought well below where it starts
constexpr float kCloseUpNear = 600.0f;
constexpr float kCloseUpFar = 1000.0f;
constexpr float kHeavyTons = 60.0f;
constexpr int kFreshSteps = 6;       // at full volume
constexpr float kWear = 0.8f;        // each step after them, of the one before
constexpr float kMurmur = 0.12f;     // and no lower
constexpr int32_t kStoodStill = 60;  // ticks: longer than the slowest stride
// apart, so that a camera hovering at one distance does not start it again
constexpr float kMovedIn = 750.0f;
constexpr float kMovedOut = 950.0f;

const WeightClass& classOf(float tons)
{
    for (size_t i = kClasses.size() - 1; i > 0; i--)
        if (tons >= kClasses[i].lightest)
            return kClasses[i];
    return kClasses.front();
}

// 16 bits as -1 to 1
float spread(uint32_t bits)
{
    return static_cast<float>(bits & 0xffffu) / 32767.5f - 1.0f;
}

}  // namespace

const char* groundName(Ground g)
{
    switch (g) {
        case Ground::Soft: return "soft";
        case Ground::Hard: return "hard";
        case Ground::Rock: return "rock";
        case Ground::Paved: return "paved";
        case Ground::Water: return "water";
    }
    return "?";
}

std::optional<Voice> voiceFor(const Footfall& step)
{
    // a weight that is no number counts as the lightest
    const float tons = std::isfinite(step.tons) ? step.tons : 0.0f;
    const WeightClass& c = classOf(tons);
    if (!(step.cameraDistance < c.reach))  // nor when it is no number
        return std::nullopt;

    const float along = std::clamp((tons - c.lightest) / (c.heaviest - c.lightest), 0.0f, 1.0f);
    const float closeness = std::min((c.reach - step.cameraDistance) / (c.reach - kNear), 1.0f);
    Voice v;
    v.slot = c.slot;
    v.pitch = (c.pitchLightest + (c.pitchHeaviest - c.pitchLightest) * along) * (1.0f + kPitchSpread * spread(step.seed));
    // squared: near steps stand out, far ones fade slowly
    v.volume = c.volume * closeness * closeness * (step.running ? kRunning : 1.0f) * (1.0f + kVolumeSpread * spread(step.seed >> 16));
    return v;
}

float lengthOf(const Voice& v)
{
    return (v.slot == kSlotHeavyStep ? 2.58f : 0.47f) / v.pitch;
}

uint32_t seedOf(uint32_t mech, uint32_t step)
{
    return ground_scatter::hash32(ground_scatter::hash32(mech + 0x9e3779b9u) + step);
}

float styleVolume(Style style, float tons, float cameraDistance, float worn)
{
    // smooth from silent at kCloseUpFar to full at kCloseUpNear
    const float t = std::clamp((kCloseUpFar - cameraDistance) / (kCloseUpFar - kCloseUpNear), 0.0f, 1.0f);
    const float closeUp = t * t * (3.0f - 2.0f * t);
    switch (style) {
        case Style::Off: return 0.0f;
        case Style::Quiet: return 0.5f;
        case Style::Normal: return 1.0f;
        case Style::CloseUp: return closeUp;
        case Style::WearsOff: return worn;
        case Style::CloseUpWearsOff: return closeUp * worn;
        case Style::HeavyOnly: return tons >= kHeavyTons ? 1.0f : 0.0f;
    }
    return 1.0f;
}

float Habit::landed(uint32_t mech, int32_t tick, float cameraDistance)
{
    Mech& m = mechs_[mech];
    const bool movedIn = !m.closeBy && (cameraDistance < kMovedIn);
    if (movedIn || (tick < m.last) || (tick - m.last > kStoodStill))
        m.steps = 0;
    if (movedIn)
        m.closeBy = true;
    else if (cameraDistance > kMovedOut)
        m.closeBy = false;
    m.last = tick;
    const int past = m.steps++ - kFreshSteps;
    return past < 0 ? 1.0f : std::max(std::pow(kWear, static_cast<float>(past + 1)), kMurmur);
}

float Voices::loudness(const Slot& s, double now)
{
    return s.volume * static_cast<float>(std::exp2(-(now - s.started) / kHalfLife));
}

int Voices::playing(double now) const
{
    return static_cast<int>(std::count_if(slots_.begin(), slots_.end(), [now](const Slot& s) { return live(s, now); }));
}

Voices::Choice Voices::add(uint32_t mech, const Voice& v, double now)
{
    Choice choice;
    const auto fade = [&](size_t i) {
        slots_[i].ends = now;
        choice.fade |= 1u << i;
    };

    for (size_t i = 0; i < slots_.size(); i++) {
        if (!live(slots_[i], now) || now - slots_[i].started >= kTogether)
            continue;
        if (v.volume <= slots_[i].volume) {
            choice.result = Result::Shared;
            return choice;
        }
        fade(i);
    }
    // a mech's own last step gives way to its next: the long recording would
    // overlap itself
    for (size_t i = 0; i < slots_.size(); i++)
        if (live(slots_[i], now) && slots_[i].mech == mech)
            fade(i);

    if (playing(now) >= kPlaying) {
        size_t quietest = 0;
        float least = std::numeric_limits<float>::max();
        for (size_t i = 0; i < slots_.size(); i++)
            if (live(slots_[i], now) && loudness(slots_[i], now) < least) {
                quietest = i;
                least = loudness(slots_[i], now);
            }
        if (v.volume <= least)
            return choice;  // full
        fade(quietest);
    }

    // the channel silent for longest: one just told to fade is still sounding
    size_t channel = 0;
    double longest = std::numeric_limits<double>::max();
    for (size_t i = 0; i < slots_.size(); i++)
        if (!live(slots_[i], now) && slots_[i].ends < longest) {
            channel = i;
            longest = slots_[i].ends;
        }
    slots_[channel] = {mech, v.volume, now, now + static_cast<double>(lengthOf(v))};
    choice.result = Result::Plays;
    choice.channel = static_cast<int>(channel);
    return choice;
}

}  // namespace mc2::footstep_sound
