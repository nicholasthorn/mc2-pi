// tests/unit/test_slice_letterbox.cpp
//
// Camera::updateLetterboxAndFade (mclib/camera.cpp), compiled from a source
// slice against a stub Camera. Ported from the Vulkan remaster (ffd214382):
// a movie whose outro ends before the first letterbox update starts the
// ending with the bars still at 0, and the game stayed in movie mode for good.

#include "doctest.h"

#include <cstdint>

namespace
{

using BYTE = std::uint8_t;
using DWORD = std::uint32_t;

float frameLength = 1.0f / 30.0f;

struct Camera
{
	float letterBoxPos = 0.0f;
	float letterBoxTime = 0.0f;
	BYTE letterBoxAlpha = 0;
	bool startEnding = false;
	bool inFadeMode = false;
	DWORD fadeColor = 0;
	DWORD fadeAlpha = 0;
	DWORD fadeStart = 0;
	float timeLeftToFade = 0.0f;
	float startFadeTime = 0.0f;

	static float MaxLetterBoxTime;
	static float MaxLetterBoxPos;
	static bool inMovieMode;

	void updateLetterboxAndFade(void);
};

float Camera::MaxLetterBoxTime = 5.0f;
float Camera::MaxLetterBoxPos = 0.15f;
bool Camera::inMovieMode = false;

#include "letterbox_fade.inc"

// Runs frames until the movie ends; false if it has not after `frames`.
bool endsWithin(Camera& camera, int frames)
{
	for (int i = 0; i < frames && Camera::inMovieMode; i++)
		camera.updateLetterboxAndFade();
	return !Camera::inMovieMode;
}

} // namespace

TEST_CASE("letterbox: a movie ended before its first update leaves movie mode")
{
	Camera camera;
	Camera::inMovieMode = true;
	camera.startEnding = true;	// the outro ended at once: the bars never moved
	CHECK(endsWithin(camera, 10));
	CHECK_FALSE(camera.startEnding);
	CHECK(camera.letterBoxPos == 0.0f);
	Camera::inMovieMode = false;
}

TEST_CASE("letterbox: the bars come in, then go out, and movie mode ends")
{
	Camera camera;
	Camera::inMovieMode = true;
	for (int i = 0; i < 60; i++)
		camera.updateLetterboxAndFade();
	CHECK(camera.letterBoxPos > 0.0f);
	CHECK(camera.letterBoxPos <= Camera::MaxLetterBoxPos);

	camera.startEnding = true;
	CHECK(endsWithin(camera, 60 + 2));
	CHECK(camera.letterBoxPos == 0.0f);
	CHECK(camera.letterBoxAlpha == 0);
	Camera::inMovieMode = false;
}
