// tests/unit/test_slice_radio.cpp
//
// GameSoundSystem::update's radio playback (code/gamesound.cpp), compiled from
// a source slice against stubs of the audio device and the message queue.
// Ported from the Vulkan remaster (e1c2a4d27): a message with no opening
// static started its first speech fragment without moving past it, so the
// next update played that fragment again (a callsign heard twice).

#include "doctest.h"

#include <cstddef>
#include <initializer_list>
#include <cstdint>
#include <vector>

namespace
{

using DWORD = std::uint32_t;
using MemoryPtr = unsigned char*;
using HGOSAUDIO = const unsigned char*;
constexpr bool TRUE = true, FALSE = false;
constexpr int MAX_FRAGMENTS = 8;
constexpr int RADIO_CHANNEL = 0, BETTY_CHANNEL = 1, BUZZER1 = 2;
constexpr float ALARM_TIME = 5.0f;
enum gosAudio_PlayMode { gosAudio_Stop, gosAudio_PlayOnce };
enum { gosAudio_Volume, gosAudio_UserMemory };

bool useSound = true;
bool GeneralAlarm = false;
float frameLength = 1.0f / 30.0f;

// The device: one channel, which plays until the test says it finished.
gosAudio_PlayMode channelMode = gosAudio_Stop;
std::vector<HGOSAUDIO> plays;

struct gosAudio_Format
{
	int wFormatTag, nChannels, nSamplesPerSec, nAvgBytesPerSec, nBlockAlign, wBitsPerSample, cbSize;
};
struct MC2_WAVEFORMATEX
{
	int nChannels, nSamplesPerSec, nAvgBytesPerSec, nBlockAlign;
};

gosAudio_PlayMode gosAudio_GetChannelPlayMode(int) { return channelMode; }
void gosAudio_SetChannelPlayMode(int, gosAudio_PlayMode mode) { channelMode = mode; }
void gosAudio_DestroyResource(HGOSAUDIO* handle) { *handle = nullptr; }
void gosAudio_CreateResource(HGOSAUDIO* handle, int, const char*, gosAudio_Format*, MemoryPtr data, DWORD)
{
	*handle = data;
	plays.push_back(data);
}
void gosAudio_SetChannelSlider(int, int, float) {}
void gosAudio_AssignResourceToChannel(int, HGOSAUDIO) {}
void parseRadioWave(MemoryPtr wave, long, MC2_WAVEFORMATEX** format, MemoryPtr* data, DWORD* length)
{
	static MC2_WAVEFORMATEX mono{1, 11025, 22050, 2};
	*format = &mono;
	*data = wave;
	*length = 1;
}

struct MechWarrior
{
	void setMessagePlaying() {}
	void clearMessagePlaying() {}
};

struct RadioData
{
	MemoryPtr data[MAX_FRAGMENTS] = {};
	long dataSize[MAX_FRAGMENTS] = {};
	MemoryPtr noise[MAX_FRAGMENTS] = {};
	MechWarrior* pilot = nullptr;
	long movieCode = 0;
};

struct SoundSystem
{
	static float digitalMasterVolume;
	float radioVolume = 1.0f;
	void update() {}
	bool isChannelPlaying(int) { return false; }
	void playDigitalSample(int) {}
};
float SoundSystem::digitalMasterVolume = 1.0f;

struct GameSoundSystem : SoundSystem
{
	RadioData* currentMessage = nullptr;
	RadioData* queued = nullptr;
	unsigned long messagesInQueue = 0;
	long currentFragment = 0;
	bool playingNoise = false;
	bool wholeMsgDone = true;
	HGOSAUDIO radioHandle = nullptr;
	float generalAlarmTimer = 0.0f;

	void moveFromQueueToPlaying()
	{
		currentMessage = queued;
		queued = nullptr;
		messagesInQueue = 0;
	}
	void removeCurrentMessage()
	{
		currentMessage = nullptr;
		channelMode = gosAudio_Stop;
		wholeMsgDone = TRUE;
	}
	void update(void);
};

#define VIEWER	// no ControlGui pilot video
#include "radio_playback.inc"
#undef VIEWER

unsigned char callsign[4], message[4], noise[4];

// Plays a queued message to its end: each update after the device finished
// the clip it was given, plus `busyFrames` updates while it still plays.
std::vector<HGOSAUDIO> playToEnd(RadioData& msg, int busyFrames)
{
	plays.clear();
	channelMode = gosAudio_Stop;
	GameSoundSystem sound;
	sound.queued = &msg;
	sound.messagesInQueue = 1;
	sound.update();
	for (int i = 0; i < busyFrames; i++)
		sound.update();	// the clip is still playing: nothing may restart it
	for (int i = 0; i < 8 && sound.currentMessage; i++)
	{
		channelMode = gosAudio_Stop;
		sound.update();
	}
	CHECK(sound.currentMessage == nullptr);
	CHECK(sound.wholeMsgDone);
	return plays;
}

} // namespace

TEST_CASE("radio: each fragment plays once, with and without opening static")
{
	for (bool withStatic : {false, true})
	{
		for (int busyFrames : {0, 90})
		{
			CAPTURE(withStatic);
			CAPTURE(busyFrames);
			RadioData msg;
			msg.data[0] = callsign;	// as Radio::playMessage assembles it
			msg.data[1] = message;
			msg.noise[0] = withStatic ? noise : nullptr;
			const std::vector<HGOSAUDIO> expected = withStatic
				? std::vector<HGOSAUDIO>{noise, callsign, message}
				: std::vector<HGOSAUDIO>{callsign, message};
			CHECK(playToEnd(msg, busyFrames) == expected);
		}
	}
}

TEST_CASE("radio: a message with no speech ends without playing anything")
{
	RadioData msg;
	CHECK(playToEnd(msg, 0).empty());
}
