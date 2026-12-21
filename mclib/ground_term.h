// mclib/ground_term.h
//
// The map's baked ground term as the renderer uses it
// (planning/future-features/GRAPHICS-TERRAIN.md): code/groundbake.cpp bakes it
// at mission load and fills this; MC_TextureManager::renderLists draws the
// terrain with it (shader gos_terrain) while it is on.
#pragma once

#include <cstdint>

namespace mc2::ground_term {

struct State {
    uint32_t texture = 0;     // gos texture handle, RGBA8; 0: none
    float north = 0.0f;       // the map's north-west corner, world units
    float west = 0.0f;
    float side = 1.0f;        // the map's side, world units
    float strength = 0.0f;    // 0 off, 1 on (GroundAo)
    float relief = 0.0f;      // the relief shadow's weight: 0 where the colour map has it burnt in
    bool on() const { return texture != 0 && strength > 0.0f; }
};

inline State& state()
{
    static State s;
    return s;
}

}  // namespace mc2::ground_term
