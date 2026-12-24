// mclib/ground_bake.h
//
// The ground bake's arithmetic (planning/future-features/GRAPHICS-TERRAIN.md):
// sun shadows from the terrain's relief and from buildings and trees, and
// ambient occlusion, worked out once per map on the CPU into fields over the
// map. No GL, no engine state: code/groundbake.cpp gathers the map and its
// objects, calls these, and sends the result to the GPU.
//
// World space as the terrain has it: x east, y north, z up. A field's sample
// (c, r) sits at x = originX + c * step, y = originY - r * step, so row 0 is
// the map's north edge, as Terrain::mapTopLeft3d and the colour map have it.
#pragma once

#include <cstdint>
#include <vector>

#include "math/glm_config.h"

namespace mc2::ground_bake {

struct Field {
    int side = 0;
    float originX = 0.0f;
    float originY = 0.0f;
    float step = 1.0f;
    std::vector<float> v;

    Field() = default;
    Field(int side_, float originX_, float originY_, float step_, float fill);

    float& at(int c, int r) { return v[static_cast<size_t>(r) * static_cast<size_t>(side) + static_cast<size_t>(c)]; }
    float at(int c, int r) const { return v[static_cast<size_t>(r) * static_cast<size_t>(side) + static_cast<size_t>(c)]; }
    glm::vec2 world(int c, int r) const { return {originX + static_cast<float>(c) * step, originY - static_cast<float>(r) * step}; }
    // Bilinear between samples; outside the field, the nearest edge sample.
    float sample(float x, float y) const;
};

// A rectangle of samples: columns c0 .. c1-1, rows r0 .. r1-1. Empty when c0 >= c1 or r0 >= r1.
struct Rect {
    int c0 = 0, r0 = 0, c1 = 0, r1 = 0;
    bool empty() const { return c0 >= c1 || r0 >= r1; }
};
// The samples of f within the world box [minX, maxX] x [minY, maxY], clipped to the field.
Rect rectOf(const Field& f, float minX, float minY, float maxX, float maxY);
Rect unite(const Rect& a, const Rect& b);
// r cut to the field's samples.
Rect clip(const Field& f, Rect r);

// --- the terrain

// Upward unit normal of the height field at (x, y), from differences one step apart.
glm::vec3 normalAt(const Field& heights, float x, float y);

// The remaster's terrain-shape AO, one value per height sample (1 open ground,
// lower in hollows): from each sample, the highest horizon in 8 directions out
// to 16 samples, measured against the local slope in that direction, weighted
// down with distance. A plane, flat or tilted, is 1 everywhere.
// helpers: threads to share the rows with (load_threads.h); the result is the same.
Field shapeAo(const Field& heights, unsigned helpers = 0);

// How much of the sun the ground at (x, y) sees past the terrain's relief:
// 1 lit, 0 in shadow, with a soft edge where the sun is within softAngle
// radians of the horizon line; 0 with the sun below the horizon. toSun: unit
// vector from the ground to the sun. Made once per bake: it finds the field's
// highest point, past which a ray toward the sun cannot be blocked.
class ReliefTracer {
public:
    ReliefTracer(const Field& heights, glm::vec3 toSun, float softAngle);
    float visibility(float x, float y) const;

private:
    const Field& heights_;
    glm::vec2 dir_{0.0f};  // horizontal, toward the sun
    float rise_ = 0.0f;    // the sun's height gained per wu along dir_
    float sunAngle_ = 0.0f;
    float soft_ = 0.0f;
    float top_ = 0.0f;
    bool below_ = false;
    bool overhead_ = false;
};
float reliefVisibility(const Field& heights, float x, float y, glm::vec3 toSun, float softAngle);

// --- from sun visibility to a multiplier of the colour map's light

// The colour map holds ambient plus the sun's share; in full shadow only the
// ambient is left: ambient / (ambient + sun * N.L), never below kShadowFloor
// (the remaster's floor). 1 where the sun does not reach the slope anyway.
inline constexpr float kShadowFloor = 0.4f;
float shadowMultiplier(glm::vec3 normal, glm::vec3 toSun, float sun, float ambient);

// --- buildings and trees

// A caster's shadow gets fainter the further from its foot it falls (the
// remaster's 1 - 0.65 over 0 to 480 wu of ground), as skylight fills it in.
inline constexpr float kLongShadowFade = 0.65f;
inline constexpr float kLongShadowReach = 480.0f;
float longShadowOpacity(float heightAboveGround, glm::vec3 toSun);

// The triangle's shadow on the plane z = groundZ, cast along -toSun, written
// into cover as max(cover, coverage) over the samples it covers. Nothing when
// the sun is at or below the horizon. Returns the samples it may have touched.
Rect rasterShadow(Field& cover, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 toSun, float groundZ, float coverage);

// Thin casters (a tree's needles) are narrower than a sample: they are laid
// at factor x factor points per sample into a finer field over rect, and each
// sample then takes the square root of the mean of its points (keeping the
// larger of that and what it had): a texel a quarter covered by needles reads
// half dark, close to how the runtime's crisp shadow looks from a distance.
Field finer(const Field& f, const Rect& rect, int factor);
void meanInto(Field& f, const Field& fine, const Rect& rect, int factor);

// A box filter applied twice (a tent) of the given radius in samples, from src
// into dst inside rect only, reading the samples around it: the penumbra.
// scratch (src's size) holds the first pass; dst and src must differ.
void tentBlur(const Field& src, Field& dst, Field& scratch, int radius, const Rect& rect, unsigned helpers = 0);

// A darker ring on the ground round a building's foot: at the footprint's
// edge 1 - strength, fading to 1 over width (quadratically). Under the
// footprint, hidden anyway, it is 1 - strength too, so that filtering does not
// lighten the foot. ao keeps the minimum. yaw: the footprint's turn, radians counter-clockwise from east.
struct Footprint {
    glm::vec2 centre{0.0f};
    glm::vec2 half{0.0f};
    float yaw = 0.0f;
    float width = 0.0f;
    float strength = 0.0f;
};
Rect footprintAo(Field& ao, const Footprint& fp);

// --- the texture

// One RGBA8 texel of the ground term: object shadow, AO and relief shadow as
// multipliers (0..1), and the signed depth below the water line in steps of
// kDepthStep wu round 128 (positive under water, clamped to the byte). The
// game bakes it below the water's visible edge, the plane less the mission's
// AlphaDepth (code/groundbake.cpp).
inline constexpr float kDepthStep = 0.5f;
struct Texel {
    uint8_t r, g, b, a;
};
Texel packTexel(float objectMul, float ao, float reliefMul, float waterDepth);
float unpackDepth(uint8_t a);

}  // namespace mc2::ground_bake
