// code/impactdecals.h
//
// Impact decals in the game (ImpactDecals 0-2,
// planning/future-features/GRAPHICS-TERRAIN.md item 2): the hooks the weapon
// and explosion code call, and the drawing, in the crater list. The pool and
// the art are in mclib/impact_decals.h.
//
// Render-only: the hooks copy a position and a class and touch nothing in
// gameplay; nothing here uses the game's random numbers.
#pragma once

#include "math/glm_config.h"

#include "impact_decals.h"

namespace impactdecals {

// a weapon's shot that hit the ground (not water); strength 0..1 within its class
void hit(const glm::vec3& position, mc2::impact_decals::Kind kind, float strength);
// the class of a weapon by its master component and whether its bolt is a beam
mc2::impact_decals::Kind kindOf(long masterId, bool isBeam);
// an explosion with a damage radius (deaths, mines, artillery, splash)
void explosion(const glm::vec3& position, float radius);

// in the tick, after the craters' update: reserves the triangles render() sends
// (inside the draw replay's count, so a frame with no tick draws them again)
void update();
// once a frame (per eye in a headset), after the craters
void render();
// at the end of a mission: the decals and their texture go
void release();

}  // namespace impactdecals
