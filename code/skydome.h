// code/skydome.h
//
// The sky round the stock sky ring (planning/future-features/GRAPHICS-TERRAIN.md,
// item 4, option SkyDome): a sphere round the camera, drawn before the world
// with no depth test, coloured from the ring's own textures and the fog
// (mclib/sky_dome.h). What a headset or a low camera saw past the ring was
// the clear colour. Render-only.
#pragma once

class GenericAppearance;

namespace skydome {

// Notes the mission's sky (`sky`, loaded for skyNumber). Its colours, the
// ring's top edge in its textures and the fog colour, are read the first
// time the dome is drawn, so nothing is read while SkyDome is off. Then logs
// "[SKYDOME] sky <n> horizon <rgb> zenith <rgb>".
void setSky(GenericAppearance* sky, long skyNumber);

// Draws the dome for the eye being drawn, when SkyDome is on: at once,
// before anything else of the eye's pass (no depth test), in the scene's draws.
void draw();

// Forgets the mission's sky (before `sky` goes).
void release();

}  // namespace skydome
