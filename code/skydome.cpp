// code/skydome.cpp: see skydome.h.
#include "skydome.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <vector>

#include "sky_dome.h"

#include <camera.h>
#include <cident.h>
#include <file.h>
#include <genactor.h>
#include <msl.h>
#include <txmmgr.h>
#include <utils/Image.h>
#include <utils/mc2log.h>

#include <gameos.hpp>
#include "render_options.h"

namespace skydome {
namespace {

// Far enough that the two eyes see it at infinity, inside the far plane (the
// ring is at 984 wu)
constexpr float kRadius = 900.0f;
constexpr int kSegments = 24;
constexpr int kRings = 4;
// rows of a sky texture averaged round the ring's top edge
constexpr int kEdgeRows = 4;
// a vertex this close to the ring's highest is on its top edge (shape units)
constexpr float kEdgeSlack = 1.0f;

glm::vec3 fromArgb(unsigned long c)
{
    return glm::vec3(static_cast<float>((c >> 16) & 0xff), static_cast<float>((c >> 8) & 0xff), static_cast<float>(c & 0xff)) *
           (1.0f / 255.0f);
}

// the mission's sky; the dome is rebuilt when the fog colour changes (a day cycle)
struct Corner {
    glm::vec3 offset;   // from the eye, world axes
    DWORD argb;         // as gos_vertex.frag reads it
};
struct Sky {
    glm::vec3 horizon{0.0f};
    glm::vec3 zenith{0.0f};
    bool night = false;
    bool horizonFromFog = false;   // the ring's colour could not be read
    unsigned long fog = 0;
    std::vector<Corner> dome;           // three a triangle
    std::vector<gos_VERTEX> vertices;   // the dome projected for an eye
};
std::optional<Sky> g_sky;
// the mission's sky, until the dome is first drawn (its colours are read then)
struct Pending {
    GenericAppearance* sky;
    long number;
};
std::optional<Pending> g_pending;

void rebuild(Sky& sky, unsigned long fogColor)
{
    using namespace mc2::sky_dome;
    const glm::vec3 fog = fromArgb(fogColor);
    sky.fog = fogColor & 0xffffffu;
    // without the ring's colour, the fog's, a little lighter
    if (sky.horizonFromFog) sky.horizon = glm::min(fog * 1.2f, glm::vec3(1.0f));
    sky.zenith = zenithFor(sky.horizon, fog, sky.night);
    sky.dome.clear();
    for (const mc2::sky_dome::Vertex& v : build(kSegments, kRings, sky.horizon, sky.zenith, fog))
        // untextured, so gos_vertex.frag, which reads the colour bytes as they
        // lie (the textured shaders swizzle .bgra): red in the low byte
        sky.dome.push_back({v.dir * kRadius, toArgb(glm::vec3(v.colour.b, v.colour.g, v.colour.r))});
    sky.vertices.resize(sky.dome.size());
}

// The mean colour of rows round v in a texture file, if it is a TGA we can read.
std::optional<glm::vec3> textureRows(FullPathFileName& path, float v)
{
    File file;
    if (file.open(path) != NO_ERR) return std::nullopt;
    std::vector<unsigned char> bytes(file.fileSize());
    const long got = bytes.empty() ? 0 : file.read(bytes.data(), static_cast<long>(bytes.size()));
    file.close();
    if (got <= 0) return std::nullopt;
    Image image;
    if (!image.loadTGA(bytes.data(), static_cast<size_t>(got))) return std::nullopt;
    const int channels = image.getFormat() == FORMAT_RGBA8 ? 4 : image.getFormat() == FORMAT_RGB8 ? 3 : 0;
    if (!channels) return std::nullopt;
    // Image turns TGA's blue-first bytes into red-first
    return mc2::sky_dome::meanRows(image.getPixels(), image.getWidth(), image.getHeight(), channels, v, kEdgeRows);
}

// The colour along the top edge of the ring: each texture's rows where its
// highest vertices sample it, weighed by how many there are.
std::optional<glm::vec3> ringTop(GenericAppearance* sky)
{
    TG_TypeMultiShapePtr type = sky && sky->appearType ? sky->appearType->genShape : nullptr;
    if (!type) return std::nullopt;
    float top = -std::numeric_limits<float>::max();
    type->forEachRestTriangle([&](glm::vec3 a, glm::vec3 b, glm::vec3 c, const TG_TypeTriangle&) { top = std::max({top, a.y, b.y, c.y}); });
    struct Edge { double v = 0.0; int count = 0; };
    std::map<DWORD, Edge> edges;
    type->forEachRestTriangle([&](glm::vec3 a, glm::vec3 b, glm::vec3 c, const TG_TypeTriangle& t) {
        const float y[3] = {a.y, b.y, c.y};
        const float v[3] = {t.uvdata.v0, t.uvdata.v1, t.uvdata.v2};
        for (int k = 0; k < 3; k++)
            if (y[k] > top - kEdgeSlack) {
                Edge& e = edges[t.localTextureHandle];
                e.v += v[k];
                e.count++;
            }
    });
    glm::vec3 sum(0.0f);
    int weight = 0;
    for (const auto& [texture, edge] : edges) {
        char name[1024];
        FullPathFileName path;
        if (!sky->skyTextureName(static_cast<long>(texture), name) || !objectTextureName(path, name)) continue;
        // v as the texture wraps it
        float v = static_cast<float>(edge.v / edge.count);
        v -= std::floor(v);
        if (const auto colour = textureRows(path, v)) {
            sum += *colour * static_cast<float>(edge.count);
            weight += edge.count;
        }
    }
    if (!weight) return std::nullopt;
    return sum * (1.0f / static_cast<float>(weight));
}

void load(const Pending& p, unsigned long fogColor)
{
    using namespace mc2::sky_dome;
    const std::optional<glm::vec3> edge = ringTop(p.sky);
    Sky s;
    s.horizon = edge.value_or(glm::vec3(0.0f));
    s.horizonFromFog = !edge;
    s.night = isNightSky(p.number);
    rebuild(s, fogColor);
    MC2_EVENT_NOVER_OUT(Render, "SKYDOME", "sky {} horizon {:06x}{} zenith {:06x}", p.number, toArgb(s.horizon) & 0xffffffu,
                        edge ? "" : " (from the fog)", toArgb(s.zenith) & 0xffffffu);
    g_sky = std::move(s);
}

}  // namespace

void setSky(GenericAppearance* sky, long skyNumber)
{
    g_sky.reset();
    g_pending = Pending{sky, skyNumber};
}

void draw()
{
    // the orthographic camera (Ctrl+Alt+P) would flatten the whole sphere
    if (!eye || !eye->usePerspective || !mc2::render_options::current().skyDome) return;
    if (!g_sky && g_pending) load(*g_pending, eye->fogColor);
    if (!g_sky) return;
    if ((eye->fogColor & 0xffffffu) != g_sky->fog) rebuild(*g_sky, eye->fogColor);

    gos_SetRenderState(gos_State_AlphaMode, gos_Alpha_OneZero);
    gos_SetRenderState(gos_State_Specular, FALSE);
    gos_SetRenderState(gos_State_AlphaTest, FALSE);
    gos_SetRenderState(gos_State_Texture, 0);
    gos_SetRenderState(gos_State_Fog, 0);
    gos_SetRenderState(gos_State_Culling, gos_Cull_None);
    gos_SetRenderState(gos_State_ZCompare, 0);
    gos_SetRenderState(gos_State_ZWrite, 0);

    // round the eye: the camera's origin in world axes
    const glm::vec3 origin = eye->getCameraOrigin();
    const glm::vec3 centre(-origin.x, origin.z, origin.y);
    for (size_t i = 0; i < g_sky->dome.size(); i++) {
        const Corner& c = g_sky->dome[i];
        glm::vec3 at = centre + c.offset;
        Stuff::Vector4D screen;
        // signed w: the GPU clips what is behind the eye (as the VR terrain)
        eye->projectZSigned(at, screen);
        gos_VERTEX& v = g_sky->vertices[i];
        v.x = screen.x;
        v.y = screen.y;
        v.z = screen.z;
        v.rhw = screen.w;
        v.argb = c.argb;
        v.frgb = 0xff000000;
        v.u = v.v = 0.0f;
    }
    gos_DrawTriangles(g_sky->vertices.data(), static_cast<int>(g_sky->vertices.size()));

    gos_SetRenderState(gos_State_ZCompare, 1);
    gos_SetRenderState(gos_State_ZWrite, 1);
}

void release()
{
    g_sky.reset();
    g_pending.reset();
}

}  // namespace skydome
