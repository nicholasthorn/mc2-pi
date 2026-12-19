// code/impactdecals.cpp: see impactdecals.h.
#include "impactdecals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "camera.h"
#include "cmponent.h"
#include "crater.h"
#include "move.h"
#include "terrain.h"
#include "txmmgr.h"
#include "render_options.h"

extern float scenarioTime;

namespace impactdecals {
namespace {

namespace id = mc2::impact_decals;

// the ring's size by level (the remaster's)
constexpr std::array<int, 3> kCapacity{0, 96, 256};
// a decal longer than this is cut 3 x 3, so it follows the ground
constexpr float kSubdivideOver = 20.0f;
// an explosion higher than this over the ground leaves no mark (aircraft, a
// building's top)
constexpr float kMaxBlastHeight = 30.0f;
// lifted off the ground a little, as the craters are by their depth test
constexpr float kLift = 0.3f;
constexpr DWORD kFlags = MC2_ISCRATERS | MC2_DRAWALPHA | MC2_ISTERRAIN;

// a decal's points on the ground, worked out when its shape changes
struct Ground {
    uint32_t generation = 0;
    int side = 0;  // points a side: 2, or 4 when cut 3 x 3
    std::array<glm::vec3, 16> points{};
};

struct State {
    id::Pool pool;
    std::vector<Ground> ground;
    std::vector<DWORD> atlas;  // the art as the texture manager takes it
    DWORD texture = 0xffffffff;  // mcTextureManager node
    // what update() reserved triangles for, and render() draws
    std::vector<int> drawList;
};
State g;

int capacityNow()
{
    const int level = std::clamp(mc2::render_options::current().impactDecals, 0, 2);
    return kCapacity[static_cast<size_t>(level)];
}

// the ring follows the option (an empty ring when it changes)
void sync()
{
    const int capacity = capacityNow();
    if (capacity != g.pool.capacity()) {
        g.pool.resize(capacity);
        g.ground.assign(static_cast<size_t>(capacity), Ground{});
        g.drawList.clear();
    }
}

// water takes no mark (the stock craters skip it too)
bool onWater(const glm::vec3& position)
{
    if (!GameMap)
        return false;
    int row = 0, col = 0;
    land->worldToCell(position, row, col);
    return GameMap->inBounds(row, col) && (GameMap->getDeepWater(row, col) || GameMap->getShallowWater(row, col));
}

void add(const glm::vec3& position, id::Kind kind, float strength)
{
    if (onWater(position))
        return;
    sync();
    id::Impact hit;
    hit.x = position.x;
    hit.y = position.y;
    hit.kind = kind;
    hit.strength = strength;
    g.pool.add(hit, scenarioTime);
}

const Ground& groundOf(int slot)
{
    const id::Decal& d = g.pool.slots()[static_cast<size_t>(slot)];
    Ground& gr = g.ground[static_cast<size_t>(slot)];
    if (gr.generation == d.generation && gr.side)
        return gr;
    gr.generation = d.generation;
    gr.side = d.length > kSubdivideOver ? 4 : 2;
    const float c = std::cos(d.angle), s = std::sin(d.angle);
    for (int j = 0; j < gr.side; j++)
        for (int i = 0; i < gr.side; i++) {
            const float along = (static_cast<float>(i) / static_cast<float>(gr.side - 1) - 0.5f) * d.length;
            const float across = (static_cast<float>(j) / static_cast<float>(gr.side - 1) - 0.5f) * d.width;
            glm::vec3 p(d.x + along * c - across * s, d.y + along * s + across * c, 0.0f);
            p.z = land->getTerrainElevation(p) + kLift;
            gr.points[static_cast<size_t>(j * gr.side + i)] = p;
        }
    return gr;
}

int trianglesOf(int slot)
{
    const int side = g.pool.slots()[static_cast<size_t>(slot)].length > kSubdivideOver ? 4 : 2;
    return (side - 1) * (side - 1) * 2;
}

bool ensureTexture()
{
    if (g.texture != 0xffffffff)
        return true;
    if (!mcTextureManager)
        return false;
    if (g.atlas.empty()) {
        const std::vector<uint32_t> art = id::makeAtlas();
        g.atlas.assign(art.begin(), art.end());
    }
    g.texture = mcTextureManager->textureFromMemory(g.atlas.data(), gos_Texture_Alpha, 0, id::kAtlasSize);
    return g.texture != 0xffffffff;
}

DWORD channel(DWORD argb, int shift)
{
    return (argb >> shift) & 0xffu;
}

}  // namespace

id::Kind kindOf(long masterId, bool isBeam)
{
    if (masterId < 0 || masterId >= MasterComponent::numComponents)
        return id::Kind::Ballistic;
    switch (MasterComponent::masterList[masterId].getWeaponAmmoType()) {
        case WEAPON_AMMO_NONE:
            return isBeam ? id::Kind::Laser : id::Kind::Ppc;
        case WEAPON_AMMO_SRM:
        case WEAPON_AMMO_LRM:
        case WEAPON_AMMO_ST:
            return id::Kind::Missile;
        default:
            return id::Kind::Ballistic;
    }
}

void hit(const glm::vec3& position, id::Kind kind, float strength)
{
    if (!land || capacityNow() == 0)
        return;
    add(position, kind, strength);
}

void explosion(const glm::vec3& position, float radius)
{
    if (!land || radius <= 0.0f || capacityNow() == 0)
        return;
    glm::vec3 p = position;
    if (p.z - land->getTerrainElevation(p) > kMaxBlastHeight)
        return;
    // small splashes mark like a missile, big ones (40 to 80 wu across) like a blast
    if (radius < 20.0f)
        add(p, id::Kind::Missile, std::clamp((radius - 5.0f) / 15.0f, 0.0f, 1.0f));
    else
        add(p, id::Kind::Blast, std::clamp((radius * 2.0f - 40.0f) / 40.0f, 0.0f, 1.0f));
}

void update()
{
    sync();
    g.drawList.clear();
    if (g.pool.capacity() == 0 || !land || !ensureTexture())
        return;
    for (int i = 0; i < g.pool.capacity(); i++) {
        if (!g.pool.live(i, scenarioTime))
            continue;
        g.drawList.push_back(i);
        for (int t = trianglesOf(i); t > 0; t--)
            mcTextureManager->addTriangle(g.texture, kFlags);
    }
}

void render()
{
    if (g.drawList.empty() || !eye || !land || g.texture == 0xffffffff)
        return;
    const float now = scenarioTime;
    const glm::vec3 eyePosition(eye->getCameraOrigin());
    const float du = 1.0f / static_cast<float>(id::kCells);

    for (int slot : g.drawList) {
        const id::Decal& d = g.pool.slots()[static_cast<size_t>(slot)];
        const Ground& gr = groundOf(slot);
        const int n = gr.side;

        // project; far clip and haze as the craters do
        std::array<Stuff::Vector4D, 16> screen;
        bool onScreen = false;
        for (int k = 0; k < n * n; k++)
            onScreen |= eye->projectZ(gr.points[static_cast<size_t>(k)], screen[static_cast<size_t>(k)]);
        const glm::vec3& centre = gr.points[static_cast<size_t>((n / 2) * n + n / 2)];
        float haze = 0.0f;
        bool tooFar = false;
        if (eye->usePerspective) {
            const float distance = glm::length(glm::vec3(-centre.x, centre.z, centre.y) - eyePosition);
            tooFar = distance > Camera::MaxClipDistance;
            if (distance > Camera::MinHazeDistance)
                haze = (distance - Camera::MinHazeDistance) * Camera::DistanceFactor;
        }

        if (!onScreen || tooFar)
            continue;  // its reserved triangles go unused, as a crater's do

        // a dark scorch in the ground's light, glowing faintly while hot;
        // its alpha fades it out
        DWORD light = 0, fog = 0;
        craterLightAndFog(centre, haze, light, fog);
        const float h = id::heat(d, now) * 0.6f;
        const float alpha = id::opacity(d, now);
        auto tint = [&](int shift, float glow) {
            const float dark = static_cast<float>(channel(light, shift)) * 0.22f;
            return static_cast<DWORD>(std::clamp(dark + (glow * 255.0f - dark) * h, 0.0f, 255.0f));
        };
        const DWORD argb = (static_cast<DWORD>(std::lround(alpha * 255.0f)) << 24) | (tint(16, 1.0f) << 16) |
                           (tint(8, 0.5f) << 8) | tint(0, 0.15f);

        const id::Cell cell = id::atlasCell(d.kind, d.variant);
        auto vertex = [&](int i, int j) {
            const size_t k = static_cast<size_t>(j * n + i);
            gos_VERTEX v;
            v.x = screen[k].x;
            v.y = screen[k].y;
            v.z = screen[k].z;
            v.rhw = screen[k].w;
            v.u = (static_cast<float>(cell.col) + static_cast<float>(i) / static_cast<float>(n - 1)) * du;
            v.v = (static_cast<float>(cell.row) + static_cast<float>(j) / static_cast<float>(n - 1)) * du;
            v.argb = argb;
            v.frgb = fog;
            return v;
        };
        for (int j = 0; j + 1 < n; j++)
            for (int i = 0; i + 1 < n; i++) {
                gos_VERTEX a[3] = {vertex(i, j), vertex(i + 1, j), vertex(i + 1, j + 1)};
                gos_VERTEX b[3] = {vertex(i, j), vertex(i + 1, j + 1), vertex(i, j + 1)};
                mcTextureManager->addVertices(g.texture, a, kFlags);
                mcTextureManager->addVertices(g.texture, b, kFlags);
            }
    }
}

void release()
{
    if (g.texture != 0xffffffff && mcTextureManager)
        mcTextureManager->removeTextureNode(g.texture);
    g = State{};
}

}  // namespace impactdecals
