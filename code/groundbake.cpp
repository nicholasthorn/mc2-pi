// code/groundbake.cpp: the map's ground term, baked at mission load (groundbake.h).
//
// The arithmetic is mclib/ground_bake.cpp (unit-tested); this file gathers the
// map and its objects, and keeps the result up to date as casters fall.
#include "groundbake.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <optional>
#include <unordered_set>
#include <vector>


#include "ground_bake.h"
#include "ground_term.h"
#include "load_threads.h"

// legacy headers through the include path (-isystem), so the strict warnings
// report this file only
#include <bdactor.h>
#include <bldng.h>
#include <camera.h>
#include <gameobj.h>
#include <math/mc2_math.h>
#include <math/mc2_xform.h>
#include <msl.h>
#include <objmgr.h>
#include <terrain.h>
#include <terrobj.h>
#include <utils/mc2log.h>

#include <gameos.hpp>
#include <gos_ground_term.h>
#include "render_options.h"

namespace groundbake {

namespace gb = mc2::ground_bake;

namespace {

// Ground texel size, world units; the texture's side is capped.
constexpr float kTexelWu = 8.0f;
constexpr int kMaxTexels = 2048;
// The penumbra: a tent of this radius, in texels.
constexpr int kBlurRadius = 1;
// Points a texel side when laying a shadow.
constexpr int kSubsamples = 4;
// The ring round a building's foot (the spec's building-base AO).
constexpr float kFootWidthPerHeight = 0.3f;
constexpr float kFootMaxWidth = 24.0f;
constexpr float kFootStrength = 0.35f;
// A tree's shadow lets light through its gaps.
constexpr float kTreeCoverage = 0.8f;
// A sun that goes round slower than this (seconds a cycle) is taken as still:
// mc2_05 and mc2_14 (864000 s) move it 1.5 degrees an hour, mc2_demo (500 s)
// all the way round in minutes, which only the runtime shadows can follow.
constexpr float kStillSunCycle = 100000.0f;
// Look for fallen casters every this many frames.
constexpr int kScanFrames = 8;

// What the caster looked like when baked; any change and it is baked out.
struct Caster {
    GameObject* object = nullptr;
    unsigned long kind = 0;  // BUILDING_APPR_TYPE or TREE_APPR_TYPE
    const TG_TypeMultiShape* shape = nullptr;
    // the object's own pose: its appearance has none until first drawn
    unsigned char status = 0;
    float rotation = 0.0f;
    glm::vec3 position{0.0f};
    float coverage = 1.0f;
    bool foot = false;  // a building with a base-AO ring (not a forest clump)
    gb::Rect shadow;  // the cover samples its shadow may touch
    bool live = true;
};

struct Bake {
    int side = 0;  // texels per side
    gb::Field heights;
    gb::Field raw;  // object shadow cover before the blur, 0..1
    gb::Field cover;  // raw blurred
    gb::Field scratch;  // the blur's first pass
    std::vector<gb::Texel> texels;
    glm::vec3 toSun{0.0f, 0.0f, 1.0f};
    float sun = 0.0f, ambient = 1.0f;
    bool sunShadows = false;  // a sun up to cast them; the Shadows option weighs them in the shader
    std::vector<Caster> casters;
    std::unordered_set<const GameObject*> baked;  // live casters: their runtime shadow is skipped
    gb::Rect dirty;
    int frame = 0;
};

Bake* current = nullptr;

// Shape space as the shapes have it (x west, y up, z north) to the map's world (x east, y north, z up).
glm::vec3 toWorld(const glm::vec3& s) { return {-s.x, s.z, s.y}; }

glm::mat4 shapeToWorld(const glm::vec3& position, float pitchDeg, float yawDeg)
{
    glm::mat4 m(1.0f);
    const glm::quat q = mc2::math::quatFromEuler(mc2::math::Euler(pitchDeg * DEGREES_TO_RADS, yawDeg * DEGREES_TO_RADS, 0.0f));
    mc2::math::buildRotation(m, q);
    mc2::math::buildTranslation(m, glm::vec3(-position.x, position.z, position.y));
    return m;
}


float channelMean(unsigned char r, unsigned char g, unsigned char b)
{
    return (static_cast<float>(r) + static_cast<float>(g) + static_cast<float>(b)) / (3.0f * 255.0f);
}

// The shape whose rest pose is baked, and the caster's pose, or nothing when
// the runtime keeps its shadow (a mod's model, a damaged or moving shape).
std::optional<Caster> casterFor(GameObject* obj)
{
    AppearancePtr app = obj ? obj->getAppearance() : nullptr;
    if (!app) return std::nullopt;
    Caster out;
    const unsigned long kind = app->getAppearanceClass();
    if (kind == BUILDING_APPR_TYPE) {
        auto* b = static_cast<BldgAppearance*>(app);
        if (!b->appearType || !b->bldgShape || b->bldgShape->HasModel()) return std::nullopt;
        if (b->status != OBJECT_STATUS_NORMAL || b->appearType->spinMe) return std::nullopt;
        out.shape = b->appearType->bldgShadowShape ? b->appearType->bldgShadowShape : b->appearType->bldgShape[0];
        out.rotation = b->rotation;  // set at load; Building draws with it
        out.foot = !b->appearType->isForestClump;
    } else if (kind == TREE_APPR_TYPE) {
        auto* t = static_cast<TreeAppearance*>(app);
        if (!t->appearType || !t->treeShape || t->treeShape->HasModel()) return std::nullopt;
        if (t->status != OBJECT_STATUS_NORMAL) return std::nullopt;
        out.shape = t->appearType->treeShadowShape ? t->appearType->treeShadowShape : t->appearType->treeShape[0];
        out.rotation = obj->getRotation();  // TerrainObject draws with its own
        out.coverage = kTreeCoverage;
    } else {
        return std::nullopt;
    }
    if (!out.shape) return std::nullopt;
    out.object = obj;
    out.kind = kind;
    out.position = obj->getPosition();
    out.status = obj->getStatus();
    return out;
}

// Bit for bit: any move at all, however small, and the caster is baked out.
bool same(const glm::vec3& a, const glm::vec3& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }
bool same(float a, float b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }

// Destroyed (a building's wreck, a tree felled) or moved.
bool changed(const Caster& c)
{
    GameObject* o = c.object;
    if (o->getStatus() != c.status || !same(o->getPosition(), c.position)) return true;
    return c.kind == TREE_APPR_TYPE && !same(o->getRotation(), c.rotation);
}

// Lays c's shadow into raw; returns the samples it touched. Laid at
// kSubsamples x kSubsamples points a texel, so a tree's needles darken their
// texels by how much of them they cover. Safe on several threads at once, in any
// order: raw keeps the darkest, and rawMutex covers it.
std::mutex rawMutex;
gb::Rect castShadow(Bake& b, const Caster& c)
{
    const glm::mat4 m = shapeToWorld(c.position, 0.0f, c.rotation);
    const float groundZ = c.position.z;
    const glm::vec2 slide = glm::vec2(b.toSun) / b.toSun.z;
    std::vector<glm::vec3> tris;
    glm::vec2 lo(1e30f), hi(-1e30f);
    c.shape->forEachRestTriangle([&](const glm::vec3& sa, const glm::vec3& sb, const glm::vec3& sc, const TG_TypeTriangle&) {
        for (const glm::vec3* s : {&sa, &sb, &sc}) {
            const glm::vec3 p = toWorld(mc2::math::transformPoint(*s, m));
            const glm::vec2 onGround = glm::vec2(p) - slide * std::max(0.0f, p.z - groundZ);
            lo = glm::min(lo, onGround);
            hi = glm::max(hi, onGround);
            tris.push_back(p);
        }
    });
    if (tris.empty()) return {};
    const float pad = b.raw.step;
    const gb::Rect rect = gb::rectOf(b.raw, lo.x - pad, lo.y - pad, hi.x + pad, hi.y + pad);
    if (rect.empty()) return rect;
    gb::Field fine = gb::finer(b.raw, rect, kSubsamples);
    for (size_t i = 0; i + 2 < tris.size(); i += 3) {
        const float above = std::max(0.0f, (tris[i].z + tris[i + 1].z + tris[i + 2].z) / 3.0f - groundZ);
        const float coverage = c.coverage * gb::longShadowOpacity(above, b.toSun);
        gb::rasterShadow(fine, tris[i], tris[i + 1], tris[i + 2], b.toSun, groundZ, coverage);
    }
    const std::lock_guard<std::mutex> lock(rawMutex);
    gb::meanInto(b.raw, fine, rect, kSubsamples);
    return rect;
}

// The darker ring round a building's foot, from its shape's rest bounds.
void footprint(gb::Field& ao, const Caster& c)
{
    glm::vec3 lo(1e30f), hi(-1e30f);
    c.shape->forEachRestTriangle([&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& d, const TG_TypeTriangle&) {
        for (const glm::vec3* p : {&a, &b, &d}) {
            lo = glm::min(lo, *p);
            hi = glm::max(hi, *p);
        }
    });
    const float height = hi.y - std::max(lo.y, 0.0f);
    if (!(height > 1.0f) || hi.x <= lo.x || hi.z <= lo.z) return;
    const glm::mat4 m = shapeToWorld(c.position, 0.0f, c.rotation);
    const glm::vec3 centre = toWorld(mc2::math::transformPoint(glm::vec3((lo.x + hi.x) * 0.5f, 0.0f, (lo.z + hi.z) * 0.5f), m));
    const glm::vec3 xAxis = toWorld(mc2::math::transformVector(glm::vec3(1.0f, 0.0f, 0.0f), m));
    gb::Footprint fp;
    fp.centre = glm::vec2(centre);
    fp.half = glm::vec2((hi.x - lo.x) * 0.5f, (hi.z - lo.z) * 0.5f);
    fp.yaw = std::atan2(xAxis.y, xAxis.x);
    fp.width = std::min(height * kFootWidthPerHeight, kFootMaxWidth);
    fp.strength = kFootStrength;
    gb::footprintAo(ao, fp);
}

void gatherCasters(Bake& b)
{
    auto add = [&](GameObject* obj) {
        std::optional<Caster> c = casterFor(obj);
        if (!c) return;
        b.baked.insert(obj);
        b.casters.push_back(*c);
    };
    for (long i = 0; i < ObjectManager->getNumTerrainObjects(); i++)
        add(ObjectManager->getTerrainObject(i));
    for (long i = 0; i < ObjectManager->getNumBuildings(); i++)
        add(ObjectManager->getBuilding(i));
}

// The light multiplier of texel (c, r) under its blurred shadow cover.
float objectMulAt(const Bake& b, int c, int r)
{
    const float cover = b.cover.at(c, r);
    if (cover <= 0.0f) return 1.0f;
    const glm::vec2 w = b.cover.world(c, r);
    const float mul = gb::shadowMultiplier(gb::normalAt(b.heights, w.x, w.y), b.toSun, b.sun, b.ambient);
    return 1.0f - cover * (1.0f - mul);
}

// R from the blurred cover (G, B, A kept) over rect.
void writeShadow(Bake& b, const gb::Rect& rect)
{
    for (int r = rect.r0; r < rect.r1; r++)
        for (int c = rect.c0; c < rect.c1; c++) {
            gb::Texel& t = b.texels[static_cast<size_t>(r) * static_cast<size_t>(b.side) + static_cast<size_t>(c)];
            t.r = gb::packTexel(objectMulAt(b, c, r), 1.0f, 1.0f, 0.0f).r;
        }
}

void upload(const Bake& b, const gb::Rect& rect)
{
    const DWORD tex = mc2::ground_term::state().texture;
    if (!tex || rect.empty()) return;
    const int w = rect.c1 - rect.c0;
    if (w == b.side) {  // whole rows lie in texels as they are
        gos_UpdateTextureRect(tex, 0, rect.r0, w, rect.r1 - rect.r0,
                              reinterpret_cast<const BYTE*>(&b.texels[static_cast<size_t>(rect.r0) * static_cast<size_t>(w)]));
        return;
    }
    std::vector<gb::Texel> rows(static_cast<size_t>(w) * static_cast<size_t>(rect.r1 - rect.r0));
    for (int r = rect.r0; r < rect.r1; r++)
        std::copy_n(&b.texels[static_cast<size_t>(r) * static_cast<size_t>(b.side) + static_cast<size_t>(rect.c0)], w,
                    &rows[static_cast<size_t>(r - rect.r0) * static_cast<size_t>(w)]);
    gos_UpdateTextureRect(tex, rect.c0, rect.r0, w, rect.r1 - rect.r0, reinterpret_cast<const BYTE*>(rows.data()));
}

gb::Rect grow(const gb::Field& f, const gb::Rect& r, int by)
{
    if (r.empty()) return r;
    return gb::clip(f, gb::Rect{r.c0 - by, r.r0 - by, r.c1 + by, r.r1 + by});
}

bool overlaps(const gb::Rect& a, const gb::Rect& b)
{
    return !a.empty() && !b.empty() && a.c0 < b.c1 && b.c0 < a.c1 && a.r0 < b.r1 && b.r0 < a.r1;
}

// Bakes the object shadows in dirty again from the live casters.
void rebake(Bake& b)
{
    const gb::Rect region = grow(b.raw, b.dirty, 2 * kBlurRadius);
    b.dirty = {};
    if (region.empty()) return;
    for (int r = region.r0; r < region.r1; r++)
        for (int c = region.c0; c < region.c1; c++)
            b.raw.at(c, r) = 0.0f;
    // casters reaching into the region lay their shadows again; elsewhere max() leaves raw as it was
    for (const Caster& c : b.casters)
        if (c.live && overlaps(c.shadow, region)) castShadow(b, c);
    gb::tentBlur(b.raw, b.cover, b.scratch, kBlurRadius, region);
    writeShadow(b, region);
    upload(b, region);
}

}  // namespace

std::optional<glm::vec3> sunDirection()
{
    if (!eye || eye->getIsNight()) return std::nullopt;
    TG_LightPtr* lights = eye->getWorldLights();
    if (!lights) return std::nullopt;
    for (long i = 0; i < eye->getNumLights(); i++) {
        if (!lights[i] || !lights[i]->active || lights[i]->lightType != TG_LIGHT_INFINITE) continue;
        glm::vec3 d = toWorld(mc2::math::localForwardInWorld(lights[i]->lightToWorld));
        if (d.z < 0.0f) d = -d;
        if (d.z < 0.05f) return std::nullopt;  // a sun on the horizon casts the map into one long shadow
        return glm::normalize(d);
    }
    return std::nullopt;
}

void bake(std::string_view missionName)
{
    release();
    // without the material nothing would show it, and the runtime shadows it replaces would be lost
    // GroundAo off: no bake, the runtime shadows as before
    if (!mc2::render_options::current().groundAo) return;
    if (!land || !ObjectManager || Terrain::realVerticesMapSide < 2 || !gos_GroundTermAvailable()) return;
    const auto start = std::chrono::steady_clock::now();

    const unsigned helpers = mc2::loadThreads();
    auto* b = new Bake;
    const float west = Terrain::mapTopLeft3d.x;
    const float north = Terrain::mapTopLeft3d.y;
    const float mapSide = Terrain::worldUnitsMapSide;
    b->side = std::clamp(static_cast<int>(std::ceil(mapSide / kTexelWu)), 16, kMaxTexels);
    const float step = mapSide / static_cast<float>(b->side);

    // the terrain, one sample per vertex
    const int vs = static_cast<int>(Terrain::realVerticesMapSide);
    b->heights = gb::Field(vs, west, north, Terrain::worldUnitsPerVertex, 0.0f);
    for (int r = 0; r < vs; r++)
        for (int c = 0; c < vs; c++)
            b->heights.at(c, r) = land->getVertexHeight(r * vs + c);
    const gb::Field shapeAo = gb::shapeAo(b->heights, helpers);

    // the light the colour map was lit with
    if (eye) {
        b->sun = channelMean(eye->lightRed, eye->lightGreen, eye->lightBlue);
        b->ambient = channelMean(eye->ambientRed, eye->ambientGreen, eye->ambientBlue);
    }
    const std::optional<glm::vec3> toSun = sunDirection();
    const bool stillSun = !eye || eye->day2NightTransitionTime <= 0.0f || eye->day2NightTransitionTime >= kStillSunCycle;
    b->sunShadows = toSun.has_value() && stillSun;
    if (toSun) b->toSun = *toSun;

    // texel centres
    const float half = step * 0.5f;
    b->raw = gb::Field(b->side, west + half, north - half, step, 0.0f);
    gb::Field footAo(b->side, west + half, north - half, step, 1.0f);

    gatherCasters(*b);
    if (b->sunShadows)
        mc2::parallelFor(helpers, static_cast<int>(b->casters.size()), [b](int first, int last) {
            for (int i = first; i < last; i++) {
                Caster& c = b->casters[static_cast<size_t>(i)];
                c.shadow = castShadow(*b, c);
            }
        });
    for (const Caster& c : b->casters)
        if (c.foot) footprint(footAo, c);
    b->cover = b->raw;
    b->scratch = b->raw;
    gb::tentBlur(b->raw, b->cover, b->scratch, kBlurRadius, gb::Rect{0, 0, b->side, b->side}, helpers);

    // the depth below the water line a player sees: the stock water is
    // nearly clear (AlphaShallow) down to the mission's AlphaDepth
    // (TerrainQuad::drawWater), so the shoreline is drawn from there
    const float water = Terrain::waterElevation - MapData::alphaDepth;
    b->texels.resize(static_cast<size_t>(b->side) * static_cast<size_t>(b->side));
    mc2::parallelFor(helpers, b->side, [&](int first, int last) {
    for (int r = first; r < last; r++)
        for (int c = 0; c < b->side; c++) {
            const glm::vec2 w = b->cover.world(c, r);
            const glm::vec3 n = gb::normalAt(b->heights, w.x, w.y);
            const float lit = b->sunShadows ? std::max(glm::dot(n, b->toSun), 0.0f) : 0.0f;
            const float objectMul = objectMulAt(*b, c, r);
            // AO darkens the ambient light only
            const float total = b->ambient + b->sun * lit;
            const float ambientShare = total > 0.0f ? b->ambient / total : 1.0f;
            const float ao = shapeAo.sample(w.x, w.y) * footAo.at(c, r);
            const float aoMul = 1.0f - (1.0f - ao) * ambientShare;
            b->texels[static_cast<size_t>(r) * static_cast<size_t>(b->side) + static_cast<size_t>(c)] =
                gb::packTexel(objectMul, aoMul, 1.0f, water - b->heights.sample(w.x, w.y));
        }
    });

    const DWORD packed = (static_cast<DWORD>(b->side) << 16) | static_cast<DWORD>(b->side);
    const DWORD tex = gos_NewEmptyTexture(gos_Texture_Alpha, "ground_term", packed, gosHint_DisableMipmap);
    if (!tex) {
        delete b;
        return;
    }
    current = b;
    mc2::ground_term::State& s = mc2::ground_term::state();
    s.texture = tex;
    s.west = west;
    s.north = north;
    s.side = mapSide;
    s.strength = 1.0f;
    s.relief = 0.0f;  // stock colour maps have the relief's shadows burnt in
    upload(*b, gb::Rect{0, 0, b->side, b->side});

    const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    MC2_EVENT_NOVER_OUT(Terrain, "GROUNDBAKE", "{} {:.0f} ms, {} texels a side, {} casters", missionName.empty() ? std::string_view("?") : missionName, ms,
                        b->side, b->casters.size());
}

void frame()
{
    Bake* b = current;
    if (!b || !b->sunShadows) return;
    if (++b->frame % kScanFrames) return;
    for (Caster& c : b->casters) {
        if (!c.live || !changed(c)) continue;
        c.live = false;
        b->baked.erase(c.object);
        b->dirty = gb::unite(b->dirty, c.shadow);
    }
    if (!b->dirty.empty()) rebake(*b);
}

bool castsBaked(const GameObject* obj)
{
    return current && current->sunShadows && current->baked.count(obj) != 0;
}

void release()
{
    mc2::ground_term::State& s = mc2::ground_term::state();
    if (s.texture) gos_DestroyTexture(s.texture);
    s = mc2::ground_term::State{};
    delete current;
    current = nullptr;
}

}  // namespace groundbake
