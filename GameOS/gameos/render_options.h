// GameOS/gameos/render_options.h
//
// The graphics options brought over from the Vulkan remaster
// (../mc2-vulkan-remastered/Gates/render_options.h): one table, so that
// options.cfg (code/prefs.cpp), the MORE OPTIONS window's Graphics section
// (code/more_options.h) and the renderer read the same keys, ranges and
// defaults. A new option is a field of Options and a row of table().
//
// GL-free and SDL-free: unit-tested in tests/unit/test_render_options.cpp.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <variant>

namespace mc2::render_options {

// The settings, under the remaster's names. The initialisers are the desktop
// defaults (the remaster's own); leanDefaults() has the Pi's and the Quest's.
struct Options {
    // texture filtering: anisotropy 0 trilinear, 1..4 = 2x, 4x, 8x, 16x (to
    // what the GPU has); the mip bias in levels, below 0 sharper
    int texAnisoTerrain = 4;
    int texAnisoProps = 4;
    int texAnisoMechs = 4;
    float texMipBias = 0.0f;

    // the scene's brightness in stops, and its gamma (above 1 lifts the
    // midtones and shadows); 0 and 1 are the shipped look
    float screenBrightness = 0.0f;
    float screenGamma = 1.0f;

    // weapons: the missile smoke trail (0 stock, 1 slim, 2 slimmer), a
    // missile model per rocket, laser beams as sharp profiles
    int missileTrail = 2;
    bool missileModels = true;
    bool proceduralBeams = true;
    bool vfxLitParticles = false;   // smoke and dust take the scene's lights

    // terrain and sky (graphics group 2, GRAPHICS-TERRAIN.md)
    bool groundAo = true;
    int impactDecals = 2;           // 0 off, 1 low, 2 full
    int shorelineLook = 1;          // 0 current, 1 foam first, 2 real waves
    bool skyDome = true;
    int valleyFog = 2;              // 0 off, 1 low, 2 high
    // stones, grass tufts and bushes round the camera (GROUND-DETAIL.md,
    // layer a): 0 off, 1 low (shorter reach, fewer), 2 high
    int groundCover = 2;
    // the terrain's detail pass in place of the stock detail texture
    // (GROUND-DETAIL.md, layer b; stock on GLES until measured on the Pi and
    // the Quest): 0 the stock texture, 1 low (variation
    // across the map and hex-tiled detail), 2 high (and relief near the camera)
    int groundDetail = 2;
    // how far from the camera the relief of groundDetail 2 reaches: 0 near,
    // 1 far (2.5 times), 2 farthest (5 times), for a headset's tabletop view,
    // where the map is small and every pixel covers more ground
    int groundDetailReach = 0;

    // not graphics, but the same table, file and window: the sound of a
    // mech's feet (FOOTSTEP-SOUND.md), as footstep_sound::Style: 0 off,
    // 1 quiet, 2 normal, then the styles on trial
    int footstepSound = 2;

    bool operator==(const Options&) const = default;
};

// The Pi's and the Quest's (any GLES build): modest anisotropy, gamma
// neutral, the rest off, until someone measures them on the hardware
// (planning/HARDWARE-TESTS.md).
Options leanDefaults();

// What this build starts with: leanDefaults() on GLES, else Options{}.
Options defaultsForThisBuild();

// in the order of Def::field's alternatives
enum class Kind { Bool, Choice, Float };
enum class Section { Filtering, Display, Effects, Sound };
enum class Applies { AtOnce, NextMission };

struct Def {
    std::string_view key;       // in options.cfg
    Section section;
    std::string_view label;
    std::string_view help;
    std::span<const std::string_view> choices;     // Kind::Choice: one name per value, from 0
    float lo = 0.0f, hi = 1.0f, step = 0.0f;       // Kind::Float: range and slider step
    Applies applies = Applies::AtOnce;
    // The renderer does something with it. An option not built yet is read
    // and written (a remaster options.cfg keeps it) but has no row.
    bool built = false;

    // the setting: a Bool, a Choice (its index) or a Float
    std::variant<bool Options::*, int Options::*, float Options::*> field{};

    Kind kind() const { return static_cast<Kind>(field.index()); }
};

std::span<const Def> table();
const Def* find(std::string_view key);

// One option's value as a number: a Bool 0 or 1, a Choice its index.
double get(const Options& o, const Def& d);
// Clamped to the option's range; a Choice rounds to the nearest value.
void set(Options& o, const Def& d, double value);

// The help with "Applies at the next mission." added where it does.
std::string_view appliesNote(const Def& d);

// The options in use. setCurrent() bumps generation(), so the renderer can
// tell its cached state is out of date.
const Options& current();
void setCurrent(const Options& o);
uint32_t generation();

// ScreenBrightness and ScreenGamma for one draw of the world, as
// shaders/include/grade.hglsl takes them: x the brightness as a scale of the
// gamma-encoded colour (2^(stops / 2.2)), y 1 / gamma, z how the draw meets
// the frame. (1, 1, 0, 0) changes nothing.
enum class GradeBlend { Over = 0, Multiply = 1, Add = 2 };
struct Grade { float x = 1.0f, y = 1.0f, z = 0.0f, w = 0.0f; };
Grade sceneGrade(const Options& o, GradeBlend blend);

// VfxLitParticles: what a blended (not additive) particle's colour is
// multiplied by under the scene's light (ambient plus half the sun), as the
// remaster's GL path had it: 70% of the way from white to that light.
// White when the option is off or the particle glows (additive).
struct Tint { float r = 1.0f, g = 1.0f, b = 1.0f; };
Tint particleTint(const Options& o, Tint light, bool additive);

// Anisotropy for a level 0..4, as GL takes it (1 = off), limited to what the
// GPU allows (maxAniso <= 1: none).
float anisotropyFor(int level, float maxAniso);

// Whether this driver ignores the anisotropy limit it is given: llvmpipe,
// Mesa's software renderer, before Mesa 24.3 (Ubuntu 22.04 has 23.2). Its
// filter loops over every texel a pixel's footprint covers, and takes the
// footprint from the neighbouring pixels' coordinates, so a jump in them (the
// ground detail's hex tiles) keeps one frame busy for good. The arguments
// are GL_RENDERER and GL_VERSION.
bool anisotropyUnlimited(std::string_view renderer, std::string_view version);

}  // namespace mc2::render_options
