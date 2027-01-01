// tests/unit/test_slice_samplefade.cpp
//
// The fade of a stopped sound in SoundSystem::update (mclib/soundsys.cpp),
// compiled from a source slice. Ported from the Vulkan remaster (e0bb741a5):
// the rain is a loop, and only sounds played once faded, so it never stopped.

#include "doctest.h"

#include <initializer_list>

namespace
{

constexpr bool TRUE = true, FALSE = false;
constexpr int MAX_DIGITAL_SAMPLES = 2;
enum gosAudio_PlayMode { gosAudio_Stop, gosAudio_PlayOnce, gosAudio_Loop };
enum { gosAudio_Volume };

gosAudio_PlayMode mode[MAX_DIGITAL_SAMPLES];
float volume[MAX_DIGITAL_SAMPLES];

gosAudio_PlayMode gosAudio_GetChannelPlayMode(long channel) { return mode[channel]; }
void gosAudio_SetChannelPlayMode(long channel, gosAudio_PlayMode newMode) { mode[channel] = newMode; }
void gosAudio_GetChannelSlider(long channel, int, float* value) { *value = volume[channel]; }
void gosAudio_SetChannelSlider(long channel, int, float value) { volume[channel] = value; }

struct Samples
{
	bool fadeDown[MAX_DIGITAL_SAMPLES] = {};
	long channelSampleId[MAX_DIGITAL_SAMPLES] = {7, 8};
	bool channelInUse[MAX_DIGITAL_SAMPLES] = {true, true};

	void update()
	{
		{
#include "sample_fade.inc"
	}
};

} // namespace

TEST_CASE("sound fade: a stopped sound fades out and ends, looped or not")
{
	for (gosAudio_PlayMode playing : {gosAudio_PlayOnce, gosAudio_Loop})
	{
		CAPTURE(int(playing));
		mode[0] = mode[1] = playing;
		volume[0] = volume[1] = 0.75f;
		Samples samples;
		samples.fadeDown[0] = true;
		samples.update();
		CHECK(mode[0] == playing);
		CHECK(volume[0] < 0.75f);
		for (int i = 0; i < 10; i++)
			samples.update();
		CHECK(mode[0] == gosAudio_Stop);
		CHECK_FALSE(samples.fadeDown[0]);
		// the other one was not stopped
		CHECK(mode[1] == playing);
		CHECK(volume[1] == 0.75f);
	}
}
