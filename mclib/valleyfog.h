// mclib/valleyfog.h
//
// Valley fog for the mission being played (option ValleyFog,
// planning/future-features/GRAPHICS-TERRAIN.md item 5; the math is
// mclib/valley_fog.h). The terrain's vertices, the objects, craters and
// missiles add it to the fog they already compute (fogByte, frgb), and the
// GPU-lit meshes take it per object (at). Render-only: nothing here feeds the
// game state.
#pragma once

#include <cstdint>
#include <string_view>

class FitIniFile;

namespace valleyfog {

// The mission's settings: a [ValleyFog] block in its FIT (f Thickness, in
// world units above the fog floor; f Coverage, 0..1), else the built-in
// table (stock mc2_03). None is no valley fog.
void readMission(FitIniFile* missionFile, std::string_view missionName);

// The fog floor, from the terrain: at the first gameplay frame, once the map
// is loaded. Cheap (milliseconds); nothing when the mission has none.
void bake();

// Once a frame before drawing: the option, the camera, the drift of the
// coverage noise.
void beginFrame();

// Is there valley fog to draw this frame?
bool active();

// How much valley fog covers the game-world point (x east, y north, z up),
// 0..1; 0 when not active.
float at(float x, float y, float z);

// `frgb` (fog in its top byte, 255 clear) with the valley fog at that point added.
uint32_t frgb(uint32_t frgb, float x, float y, float z);

// Forgets the mission's fog.
void release();

}  // namespace valleyfog
