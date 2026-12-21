// code/groundbake.h
//
// The map's ground term, baked once per mission on the CPU
// (planning/future-features/GRAPHICS-TERRAIN.md): sun shadows of the map's
// buildings and trees, ambient occlusion of the terrain's hollows and round
// building bases, and the depth under water, in one RGBA8 texture the terrain
// shader reads (mclib/ground_term.h). Render-only: it reads the map and its
// objects and changes nothing the game plays with.
#pragma once

#include <optional>
#include <string_view>

#include <math/glm_config.h>

class GameObject;

namespace groundbake {

// Bakes the term for the mission now loaded and turns it on. Logs
// "[GROUNDBAKE] <mission> <ms>".
void bake(std::string_view missionName);

// Once a frame: a baked caster that has changed (destroyed, fallen) loses its
// baked shadow, the ground round it is baked again, and its own runtime shadow
// takes over.
void frame();

// True while obj's shadow is in the bake, so the runtime pass skips it. Never
// with a moving sun (a short day cycle) or without the gos_terrain material.
bool castsBaked(const GameObject* obj);

// The direction to the sun the bake casts along, as the runtime shadows have
// it (TG_Shape::MultiTransformShadows): world space (x east, y north, z up),
// unit length, pointing up. None at night or with the sun on the horizon.
// Shared with the ground-detail pass (GROUND-DETAIL.md) for its sun_dir.
std::optional<glm::vec3> sunDirection();

// Turns the term off and frees it: at mission end.
void release();

}  // namespace groundbake
