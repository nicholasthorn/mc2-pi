// mclib/footsteps.h -- footstep sounds in the game: a mech's appearance tells
// it of each landing, and it plays one or not. The choice is footstep_sound.h;
// this has the camera, the ground, the option (FootstepSound) and the log
// (MC2_LOG=audio:debug prints every landing).
#pragma once

#include "math/glm_config.h"

#include <cstdint>

namespace footsteps {

struct Landing {
	uint32_t mech;		// tells the mechs apart (their part id)
	uint32_t step;		// its how manieth
	float tons;
	bool running;
	glm::vec3 where;	// the foot, in the game's world
};

// Reads the game and changes nothing in it.
void landed (const Landing& landing);

// Silence, at the end of a mission
void stopAll ();

} // namespace footsteps
