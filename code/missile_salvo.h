// code/missile_salvo.h
//
// MissileModels and MissileTrail (render_options.h): where each rocket of a
// missile salvo is drawn, as a function of the one bolt the game flies for
// the salvo. Render-only: the bolt's flight, its hit and every game number
// stay as they are; these rockets fan out from it, rise and weave, and come
// back to it as it lands, so they arrive when it does.
//
// Pure (no GL, no game objects): unit-tested in tests/unit/test_missile_salvo.cpp.
#pragma once

#include "math/glm_config.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace mc2::missile_salvo {

// The stock mech-lab meshes for each kind of launcher (data/tgl/<name>.tgl).
enum class Launcher { Lrm, ClanLrm, Swarm, Srm, StreakSrm, ClanStreakSrm, Thunderbolt };
std::string_view meshName(Launcher l);

// Which launcher a weapon is, from its name ("LRM 20", "Clan Streak SRM 6",
// "Thunderbolt", ...); nothing for a weapon that is not a missile launcher.
bool launcherFor(std::string_view weaponName, Launcher& out);

// How many rockets a shot of it draws: the number in its name, else LRM 5,
// MRM 10, SRM 2; always one for a Thunderbolt or Arrow. At most kMaxRockets.
constexpr int kMaxRockets = 20;
int rocketsFor(std::string_view weaponName);

// One shot: where it left, where it is aimed, where the bolt is now.
struct Flight {
    glm::vec3 launch{0.0f};
    glm::vec3 aim{0.0f};
    glm::vec3 bolt{0.0f};
    uint32_t seed = 0;      // the bolt's own number, so each shot differs and stays the same
    int rockets = 1;
};

// How far along the bolt is, 0 at launch to 1 at the aim, along the ground.
float progress(const Flight& f);

struct Rocket {
    glm::vec3 position{0.0f};
    glm::vec3 heading{1.0f, 0.0f, 0.0f};    // unit, the way it flies
    bool launched = false;                   // a rippled launch: not out of the tube yet
};

// Rocket i of the shot at progress s (0..1). The first leaves at once, the
// rest a little after, one after another; all land at s = 1.
Rocket rocketAt(const Flight& f, int i, float s);

// MissileTrail: the smoke behind each rocket, 0 thick (as the remaster's
// first look), 1 slim, 2 slimmer.
struct TrailLook {
    float growth;       // how much a puff swells as it ages
    float life;         // seconds a puff lasts
    float spacing;      // progress between puffs
};
TrailLook trailLook(int missileTrail);

// One puff of a rocket's trail.
struct Puff {
    glm::vec3 position{0.0f};
    float radius = 0.0f;
    float alpha = 0.0f;     // 0..1
};

// The puffs behind rocket i at progress s, newest first, at most max. Each
// is where the rocket was a little earlier, so nothing is kept between
// frames; flightSeconds is how long the whole flight takes.
int trailPuffs(const Flight& f, int i, float s, float flightSeconds, const TrailLook& look, Puff* out, int max);

// A stock rack mesh is several rockets and a frame round them. The pieces of
// it (connected parts, largest first) that make one rocket, as the remaster
// cut them; empty for the whole mesh (a Thunderbolt is one missile).
std::span<const int> rocketParts(Launcher l);
// The scale from the rack's units to a flying rocket's, in world units.
float rocketScale(Launcher l);

// The triangles (three corners each in corners) that belong to the listed
// parts. Corners at the same place, to a thousandth, join; parts are
// numbered largest first, ties in the order they first appear. No parts
// listed: every triangle.
std::vector<uint32_t> partTriangles(std::span<const glm::vec3> corners, std::span<const int> parts);

// The rotation, in the engine's convention (math/mc2_xform.h, as a TG shape
// takes it), that turns the mesh's nose (its -x) to point along heading
// (game axes, z up).
glm::quat noseAlong(const glm::vec3& heading);

}  // namespace mc2::missile_salvo
