// mclib/valleyfog.cpp: see valleyfog.h.
#include "valleyfog.h"

#include <cmath>
#include <optional>
#include <string>

#include "valley_fog.h"

#include <camera.h>
#include <cident.h>
#include <inifile.h>
#include <paths.h>
#include <terrain.h>
#include <utils/mc2log.h>

#include <gameos.hpp>
#include "render_options.h"

extern bool useFog;

namespace valleyfog {
namespace {

namespace gb = mc2::ground_bake;
namespace vf = mc2::valley_fog;

// the floor: the lowest ground within this reach, then smoothed (the remaster's)
constexpr float kFloorReach = 1024.0f;
constexpr int kFloorSmooth = 2;
// the coverage noise: blobs this wide, drifting this fast (wu, wu a second)
constexpr float kNoiseScale = 900.0f;
constexpr float kDriftX = 6.0f;
constexpr float kDriftY = 2.5f;

struct State {
    vf::Settings settings;
    gb::Field floor;
    // this frame's
    bool active = false;
    int level = 0;
    float eyeX = 0.0f, eyeY = 0.0f, eyeZ = 0.0f;
    float driftX = 0.0f, driftY = 0.0f;
};
std::optional<State> g_state;

std::optional<vf::Settings> settingsOf(std::string_view missionName)
{
    FullPathFileName fileName;
    fileName.init(missionPath, std::string(missionName).c_str(), ".fit");
    FitIniFile file;
    if (file.open(fileName) == NO_ERR && file.seekBlock("ValleyFog") == NO_ERR) {
        vf::Settings fromFile;
        if (file.readIdFloat("Thickness", fromFile.thickness) == NO_ERR) {
            file.readIdFloat("Coverage", fromFile.coverage);
            return fromFile;
        }
    }
    return vf::stockSettings(missionName);
}

}  // namespace

void bake(std::string_view missionName)
{
    g_state.reset();
    if (!land || Terrain::realVerticesMapSide < 2) return;
    const std::optional<vf::Settings> s = settingsOf(missionName);
    if (!s || s->thickness <= 0.0f) return;
    g_state = State{*s};
    const int vs = static_cast<int>(Terrain::realVerticesMapSide);
    gb::Field heights(vs, Terrain::mapTopLeft3d.x, Terrain::mapTopLeft3d.y, Terrain::worldUnitsPerVertex, 0.0f);
    for (int r = 0; r < vs; r++)
        for (int c = 0; c < vs; c++) heights.at(c, r) = land->getVertexHeight(r * vs + c);
    g_state->floor = vf::floorOf(heights, kFloorReach, kFloorSmooth);
    MC2_EVENT_NOVER_OUT(Terrain, "VALLEYFOG", "thickness {:.0f} coverage {:.2f}, floor {} samples a side", g_state->settings.thickness,
                        g_state->settings.coverage, vs);
}

void beginFrame()
{
    if (!g_state) return;
    g_state->level = mc2::render_options::current().valleyFog;
    g_state->active = g_state->level > 0 && useFog && g_state->floor.side > 0;
    if (eye) {
        // the eye's origin, from the camera's axes into the game's
        const glm::vec3 o = eye->getCameraOrigin();
        g_state->eyeX = -o.x;
        g_state->eyeY = o.z;
        g_state->eyeZ = o.y;
    }
    const float t = static_cast<float>(gos_GetElapsedTime());
    g_state->driftX = t * kDriftX;
    g_state->driftY = t * kDriftY;
}

bool active()
{
    return g_state && g_state->active;
}

float at(float x, float y, float z)
{
    if (!active()) return 0.0f;
    const State& s = *g_state;
    // cheapest first: none on the camera (the ground right under it is the
    // busiest), none above the bank
    const float dx = x - s.eyeX, dy = y - s.eyeY, dz = z - s.eyeZ;
    const float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 <= vf::kNear * vf::kNear) return 0.0f;
    const float above = z - s.floor.sample(x, y);
    if (above >= s.settings.thickness) return 0.0f;
    const float cover = vf::noise((x + s.driftX) / kNoiseScale, (y + s.driftY) / kNoiseScale, s.level >= 2 ? 2 : 1);
    return vf::amount(s.settings, s.level, above, cover, std::sqrt(d2));
}

uint32_t frgb(uint32_t frgb, float x, float y, float z)
{
    const float a = at(x, y, z);
    if (a <= 0.0f) return frgb;
    return (frgb & 0x00ffffffu) | (vf::addToFogByte(frgb >> 24, a) << 24);
}

void release()
{
    g_state.reset();
}

}  // namespace valleyfog
