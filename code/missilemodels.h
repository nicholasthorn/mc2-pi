// code/missilemodels.h
//
// MissileModels and MissileTrail (render_options.h): a missile shot drawn as
// one rocket per missile of the salvo, each cut from the stock mech-lab mesh
// of its launcher, with a smoke trail, in place of the classic smoke effect.
// Where each rocket is comes from code/missile_salvo.h.
//
// Render-only. The bolt still flies and hits as it did, and its gosFX trail
// still runs (Execute draws on the game's random numbers); only its Draw is
// skipped while the rockets are drawn.
//
// As the game's shapes are, a salvo is transformed in the bolt's update(),
// which counts its triangles for the texture manager, and drawn in render().
#pragma once

#include "missile_salvo.h"

namespace missile_models {

// Whether shots of this weapon (a MasterComponent id) draw as rockets now:
// the option is on, it is a missile launcher, and its mesh loaded.
bool appliesTo(long masterId, mc2::missile_salvo::Launcher& launcher, int& rockets);

// The bolt's update(): place its rockets and trails, and count what render()
// will draw. flightSeconds: how long the bolt's whole flight takes.
void update(const void* bolt, mc2::missile_salvo::Launcher launcher, const mc2::missile_salvo::Flight& flight,
            float flightSeconds);

// The bolt's render(): draw what this frame's update() placed.
void render(const void* bolt);

// The bolt has landed or is gone: its rockets are freed.
void release(const void* bolt);

// The mission ends: every rocket and the cut meshes go, with the textures.
void releaseAll();

}  // namespace missile_models
