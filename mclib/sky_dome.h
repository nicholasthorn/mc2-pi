// mclib/sky_dome.h: the sky above and below the stock sky ring
// (planning/future-features/GRAPHICS-TERRAIN.md, item 4).
//
// The ring (the "skybox" shape) covers about 15 degrees below to 27 above the
// horizon round its centre; past it a headset or a low camera saw the clear
// colour. The dome fills that, graded from the colour of the ring's own top
// edge to a darker zenith, with the fog colour below. No new art. Pure
// logic, no GL.
#pragma once

#include <cstdint>
#include <vector>

#include "math/glm_config.h"

namespace mc2::sky_dome {

// The ring seen from its centre, in radians above the horizon (984 wu out,
// 506 wu above and 260 below). The dome is a whole sphere round the camera,
// drawn before everything with no depth test: the fog colour below the
// ring, the horizon colour up to a little under the ring's top (the ring,
// drawn after it, hides the seam), then graded to the zenith.
inline constexpr float kRingTop = 0.4748f;      // atan(506 / 984)
inline constexpr float kRingBottom = -0.2585f;  // atan(-260 / 984)
inline constexpr float kOverlap = 0.035f;       // 2 degrees

// The mean colour (0..1) of `rows` rows of an image round row v * height
// (v as a texture's coordinate: 0 the first row given), tightly packed, top
// row first, `channels` bytes a pixel (3 or 4), red first. Black when empty.
glm::vec3 meanRows(const uint8_t* pixels, int width, int height, int channels, float v, int rows);

// The zenith from the horizon colour: darker by 35% and pulled toward the
// fog colour's hue (at the horizon's brightness); darker still at night.
glm::vec3 zenithFor(glm::vec3 horizon, glm::vec3 fog, bool night);

// Night skies by the remaster's grouping of the stock sky numbers.
bool isNightSky(long skyNumber);

struct Vertex {
    glm::vec3 dir;  // unit, world axes: x east, y north, z up
    glm::vec3 colour;
};

// Triangles (three vertices each) of the whole sphere: `below` from the
// nadir to kRingBottom + kOverlap, to `horizon` at the horizon, `horizon` to
// kRingTop - kOverlap, then graded to `zenith` over `rings` bands.
// `segments` round. Empty if segments < 3 or rings < 1.
std::vector<Vertex> build(int segments, int rings, glm::vec3 horizon, glm::vec3 zenith, glm::vec3 below);

// 0xAARRGGBB, opaque, from a 0..1 colour.
uint32_t toArgb(glm::vec3 colour);

}  // namespace mc2::sky_dome
