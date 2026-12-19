// mclib/valley_fog.h: fog banks in low ground
// (planning/future-features/GRAPHICS-TERRAIN.md, item 5, option ValleyFog).
//
// The remaster draws them as a full-screen pass. Here they are a height term
// folded into the per-vertex and per-object fog the game already computes:
// how far a point sits above the "fog floor" (the lowest ground round it,
// smoothed), thinned by slow coverage noise and by nearness to the camera.
// Drawn in the mission's own fog colour, as that fog is. Pure logic, no GL.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "ground_bake.h"

namespace mc2::valley_fog {

// No valley fog within this distance of the camera, so it sits in the distance.
inline constexpr float kNear = 150.0f;

// A mission's valley fog. Thickness 0 is none.
struct Settings {
    float thickness = 0.0f;  // world units above the floor
    float coverage = 0.0f;   // 0: an even bank; 1: the noise thins it to nothing in places
};

// The stock missions that have it, by the remaster's values: mc2_03.
std::optional<Settings> stockSettings(std::string_view missionName);

// The fog floor: at each sample of `heights`, the lowest height within a
// square `radius` world units each way, then box-smoothed over `smooth`
// samples each way.
mc2::ground_bake::Field floorOf(const mc2::ground_bake::Field& heights, float radius, int smooth);

// Smooth value noise in 0..1 on a unit lattice; `octaves` 1 or 2.
float noise(float x, float y, int octaves);

// How much of the valley fog covers a point, 0..1: `above` world units over
// the floor, `cover` the coverage noise there (0..1), `distance` from the
// camera. `level` is the option: 0 off, 1 low (thinner), 2 high.
float amount(const Settings& s, int level, float above, float cover, float distance);

// A fog byte as the vertices carry it (255 clear, 0 all fog) with `amount`
// of valley fog added.
uint32_t addToFogByte(uint32_t fogByte, float amount);

}  // namespace mc2::valley_fog
