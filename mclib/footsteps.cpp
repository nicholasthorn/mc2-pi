// mclib/footsteps.cpp -- see footsteps.h
#include "footsteps.h"

#include "camera.h"
#include "footstep_sound.h"
#include "move.h"
#include "render_options.h"
#include "sounds.h"
#include "soundsys.h"
#include "terrain.h"
#include <utils/mc2log.h>

#include <chrono>
#include <string_view>

extern CameraPtr eye;
extern MissionMapPtr GameMap;
extern SoundSystem* sndSystem;

namespace footsteps {

namespace {

namespace fs = mc2::footstep_sound;
using fs::Ground;

static_assert((fs::kSlotStep == FOOTFALL_SMALL) && (fs::kSlotHeavyStep == MECH_FALL_SOUND));
static_assert(fs::kChannels == FOOTSTEP_CHANNELS);

// long enough not to click, over before the channel is wanted again
constexpr float FADE_SECONDS = 0.04f;

fs::Voices voices;

// Real time: two landings a tick apart are further apart at half speed, and
// at four times the speed several ticks fall in one frame
double now ()
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Ground groundAt (const glm::vec3& p)
{
	int r = 0, c = 0;
	if (!land || !GameMap || !GameMap->map)
		return Ground::Hard;
	land->worldToCell(p, r, c);
	if ((r < 0) || (c < 0) || (r >= GameMap->height) || (c >= GameMap->width))
		return Ground::Hard;
	if (GameMap->getDeepWater(r, c) || GameMap->getShallowWater(r, c))
		return Ground::Water;
	if (GameMap->getRoad(r, c))
		return Ground::Paved;
	switch (GameMap->getTerrain(r, c))
	{
		case MC_GRASS_TYPE: case MC_MOSS_TYPE: case MC_FORESTFLOOR_TYPE:
		case MC_TUNDRA_TYPE: case MC_MUD_TYPE:
			return Ground::Soft;
		case MC_MOUNTAIN_TYPE: case MC_CLIFF_TYPE:
			return Ground::Rock;
		case MC_CONCRETE_TYPE: case MC_CEMENT2_TYPE: case MC_CEMENT3_TYPE: case MC_CEMENT4_TYPE:
		case MC_CEMENT5_TYPE: case MC_CEMENT6_TYPE: case MC_CEMENT7_TYPE: case MC_CEMENT8_TYPE:
			return Ground::Paved;
		default:	// dirt, ash and the rest
			return Ground::Hard;
	}
}

void log (const Landing& l, const fs::Footfall& f, const fs::Voice* v, std::string_view result)
{
	MC2_LOG(Audio, Debug, "[STEP] turn {} mech {} step {} tons {:.0f} {} ground {} distance {:.0f} slot {} volume {:.3f} pitch {:.3f} {}",
		turn, l.mech, l.step, l.tons, l.running ? "running" : "walking", fs::groundName(f.ground), f.cameraDistance,
		v ? v->slot : -1, v ? v->volume : 0.0f, v ? v->pitch : 0.0f, result);
}

} // namespace

void landed (const Landing& l)
{
	if (!eye)
		return;

	fs::Footfall f;
	f.tons = l.tons;
	f.running = l.running;
	f.ground = groundAt(l.where);
	f.cameraDistance = glm::length(eye->getEarPosition() - l.where);
	f.seed = fs::seedOf(l.mech, l.step);

	// Everything is worked out whatever the option and with no sound at all:
	// a run without sound then shows that none of it changes the game
	const auto voice = fs::voiceFor(f);
	const float level = fs::volumeForOption(mc2::render_options::current().footstepSound);
	if (!voice || (level <= 0.0f))
	{
		log(l, f, voice ? &*voice : nullptr, voice ? "off" : "too far");
		return;
	}

	const fs::Voices::Choice choice = voices.add(l.mech, *voice, now());
	for (int i = 0; i < fs::kChannels; i++)
		if (choice.fade & (1u << i))
			gosAudio_FadeOutChannel(FOOTSTEP_CHANNEL_START + i, FADE_SECONDS);
	if (choice.result == fs::Voices::Result::Plays)
	{
		if (sndSystem)
			sndSystem->playFootstep(choice.channel, voice->slot, voice->volume * level, voice->pitch, l.where);
		log(l, f, &*voice, "plays");
	}
	else
		log(l, f, &*voice, choice.result == fs::Voices::Result::Shared ? "shared" : "full");
}

void stopAll ()
{
	voices.clear();
	for (int i = 0; i < fs::kChannels; i++)
		gosAudio_SetChannelPlayMode(FOOTSTEP_CHANNEL_START + i, gosAudio_Stop);
}

} // namespace footsteps
