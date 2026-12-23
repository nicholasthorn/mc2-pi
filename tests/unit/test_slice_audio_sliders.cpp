// tests/unit/test_slice_audio_sliders.cpp
//
// A channel's sliders (GameOS/gameos/gameos_sound.cpp), compiled from a source
// slice against stubs of the mixer: a pitch set for one sound must not be
// heard in the next one on that channel, and changes neither volume nor pan.

#include "doctest.h"

#include "utils/audio_pan.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace
{

#ifndef _MSC_VER
#define __stdcall
#endif
#define gosASSERT(x) (void)0
#define PAUSE(x) (void)0

using DWORD = std::uint32_t;
using HGOSAUDIO = void*;
enum gosAudio_Properties { gosAudio_Common, gosAudio_Volume, gosAudio_Panning, gosAudio_Frequency };
constexpr DWORD MAX_VOLUME = 254;
constexpr float CHUNK_GAIN = 50.0f / 128.0f;
float saturate(float v) { return std::clamp(v, 0.0f, 1.0f); }

struct gosAudio
{
};
struct gosAudio_ChannelInfo
{
	HGOSAUDIO hAudio = nullptr;
	float fVolume = 0.0f, fPanning = 0.0f, fFrequency = 1.0f;
};

struct MIX_StereoGains
{
	float left, right;
};
struct MIX_Track
{
	float gain = CHUNK_GAIN, ratio = 1.0f;
	bool panned = false;
};
void MIX_SetTrackGain(MIX_Track* t, float gain) { t->gain = gain; }
void MIX_SetTrackStereo(MIX_Track* t, const MIX_StereoGains* gains) { t->panned = gains != nullptr; }
void MIX_SetTrackFrequencyRatio(MIX_Track* t, float ratio) { t->ratio = ratio; }

struct SoundEngine
{
	static constexpr int NUM_CHANNELS = 2;
	gosAudio_ChannelInfo info[NUM_CHANNELS];
	MIX_Track tracks[NUM_CHANNELS];
	gosAudio_ChannelInfo* getChannel(int i) { return &info[i]; }
	MIX_Track* getTrack(int i) { return &tracks[i]; }
};
SoundEngine* g_sound_engine = nullptr;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "audio_sliders.inc"
#pragma GCC diagnostic pop

#undef PAUSE
#undef gosASSERT
#ifndef _MSC_VER
#undef __stdcall
#endif

} // namespace

TEST_SUITE("AudioSliders")
{

TEST_CASE("a channel's pitch is its sound's alone")
{
	SoundEngine engine;
	g_sound_engine = &engine;
	gosAudio step, shot;

	gosAudio_AssignResourceToChannel(1, &step);
	gosAudio_SetChannelSlider(1, gosAudio_Volume, 0.25f, 0.0f, 0.0f);
	gosAudio_SetChannelSlider(1, gosAudio_Panning, 0.5f, 0.0f, 0.0f);
	const float gain = engine.tracks[1].gain;
	gosAudio_SetChannelSlider(1, gosAudio_Frequency, 0.85f, 0.0f, 0.0f);
	CHECK(engine.tracks[1].ratio == 0.85f);
	CHECK(engine.tracks[1].gain == gain);
	CHECK(engine.tracks[1].panned);
	CHECK(engine.tracks[0].ratio == 1.0f);
	float read = 0.0f;
	gosAudio_GetChannelSlider(1, gosAudio_Frequency, &read, nullptr, nullptr);
	CHECK(read == 0.85f);

	// the next sound sets volume and pan before it is assigned, as the game does
	gosAudio_SetChannelSlider(1, gosAudio_Volume, 0.5f, 0.0f, 0.0f);
	gosAudio_AssignResourceToChannel(1, &shot);
	CHECK(engine.tracks[1].ratio == 1.0f);
	CHECK(engine.info[1].hAudio == &shot);
	g_sound_engine = nullptr;
}

TEST_CASE("a pitch out of range is clamped, and nonsense is normal pitch")
{
	SoundEngine engine;
	g_sound_engine = &engine;
	const auto set = [&](float v) {
		gosAudio_SetChannelSlider(0, gosAudio_Frequency, v, 0.0f, 0.0f);
		return engine.tracks[0].ratio;
	};
	CHECK(set(1000.0f) == 100.0f);
	CHECK(set(0.0f) == 1.0f);
	CHECK(set(0.0001f) == 0.01f);
	CHECK(set(std::numeric_limits<float>::quiet_NaN()) == 1.0f);
	g_sound_engine = nullptr;
}

}
