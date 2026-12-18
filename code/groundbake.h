// code/groundbake.h
//
// The map's ground term, baked once per mission on the CPU
// (planning/future-features/GRAPHICS-TERRAIN.md): sun shadows of the map's
// buildings and trees, ambient occlusion of the terrain's hollows and round
// building bases, and the depth under water, in one RGBA8 texture the terrain
// shader reads (mclib/ground_term.h). Render-only: it reads the map and its
// objects and changes nothing the game plays with.
#pragma once

class GameObject;

namespace groundbake {

// Bakes the term for the mission now loaded and turns it on. Logs
// "[GROUNDBAKE] <mission> <ms>".
void bake(const char* missionName);

// Once a frame: a baked caster that has changed (destroyed, fallen) loses its
// baked shadow, the ground round it is baked again, and its own runtime shadow
// takes over.
void frame();

// True while obj's shadow is in the bake, so the runtime pass skips it.
bool castsBaked(const GameObject* obj);

// Turns the term off and frees it: at mission end.
void release();

}  // namespace groundbake
