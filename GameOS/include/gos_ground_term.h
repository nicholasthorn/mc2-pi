// GameOS/include/gos_ground_term.h
//
// The terrain's baked ground term (planning/future-features/GRAPHICS-TERRAIN.md),
// kept out of gameos.hpp so that the few files using it are all that rebuild.
#pragma once

#include "gameos.hpp"

// gos_State_Multitexture mode: Tex0 the terrain texture (u0, v0), Tex1 the
// map's baked ground term, looked up by world position (shader gos_terrain).
// Next to gos_MutitextureModes, whose last value is 6.
// 7 is gos_Multitexture_ProceduralBeam (weapon visuals, PR #322 stack)
inline constexpr DWORD gos_Multitexture_GroundTerm = 8;

// The ground term for draws in gos_Multitexture_GroundTerm: unproject (16
// floats, row by row, as GameOS takes every matrix) takes a projected vertex's (x, y, z, 1) / rhw back to
// the world; map: the map's north-west x, y and 1 / its side; params: x
// strength (0 off), y the relief shadow's weight, z the object shadows'
// weight. Flushes what is pending.
void __stdcall gos_SetGroundTerm(const float* unproject, const float* map, const float* params);

// Whether the gos_terrain material loaded: without it the terrain draws with
// gos_tex_vertex and shows no ground term, so nothing should rely on it.
bool __stdcall gos_GroundTermAvailable();

// A rectangle of an RGBA8 texture (made with gos_Texture_Alpha) from tightly
// packed RGBA8 pixels, row 0 at the top; mipmaps rebuilt. False if it cannot.
bool __stdcall gos_UpdateTextureRect(DWORD Handle, int x, int y, int w, int h, const BYTE* rgba);
