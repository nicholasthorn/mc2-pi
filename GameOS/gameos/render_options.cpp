// GameOS/gameos/render_options.cpp: see render_options.h.
#include "render_options.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <system_error>

namespace mc2::render_options {
namespace {

// one lambda for each of Def::field's alternatives
template <class... F> struct Overloads : F... { using F::operator()...; };

constexpr std::array<std::string_view, 5> kAniso{"Trilinear", "2x", "4x", "8x", "16x"};
constexpr std::array<std::string_view, 3> kTrail{"Stock", "Slim", "Slimmer"};
constexpr std::array<std::string_view, 3> kDecals{"Off", "Low", "Full"};
constexpr std::array<std::string_view, 3> kShore{"Current", "Foam first", "Real waves"};
constexpr std::array<std::string_view, 3> kValleyFog{"Off", "Low", "High"};
constexpr std::array<std::string_view, 3> kGroundCover{"Off", "Low", "High"};
constexpr std::array<std::string_view, 3> kGroundDetail{"Stock", "Low", "High"};
constexpr std::array<std::string_view, 7> kFootsteps{"Off", "Quiet", "Normal", "Close-up", "Wears off",
                                                      "Close-up + wears off", "Heavies only"};
constexpr std::array<std::string_view, 3> kGroundDetailReach{"Near", "Far", "Farthest"};

Def boolDef(std::string_view key, Section s, std::string_view label, std::string_view help, bool Options::* m,
            bool built, Applies applies = Applies::AtOnce)
{
    Def d{key, s, label, help, {}};
    d.field = m;
    d.built = built;
    d.applies = applies;
    return d;
}

Def choiceDef(std::string_view key, Section s, std::string_view label, std::string_view help,
              std::span<const std::string_view> choices, int Options::* m, bool built, Applies applies = Applies::AtOnce)
{
    Def d{key, s, label, help, choices};
    d.field = m;
    d.built = built;
    d.applies = applies;
    return d;
}

Def floatDef(std::string_view key, Section s, std::string_view label, std::string_view help, float lo, float hi,
             float step, float Options::* m, bool built)
{
    Def d{key, s, label, help, {}};
    d.lo = lo;
    d.hi = hi;
    d.step = step;
    d.field = m;
    d.built = built;
    return d;
}

const std::array<Def, 19>& defs()
{
    using S = Section;
    static const std::array<Def, 19> t{
        choiceDef("TexAnisoTerrain", S::Filtering, "Ground filtering",
                  "Keeps the ground, roads and water sharp when seen at a low angle, as on a tabletop. Higher takes more of the GPU.",
                  kAniso, &Options::texAnisoTerrain, true),
        choiceDef("TexAnisoProps", S::Filtering, "Building filtering",
                  "Keeps buildings, trees and other props sharp at a low angle.", kAniso, &Options::texAnisoProps, true),
        choiceDef("TexAnisoMechs", S::Filtering, "Mech filtering",
                  "Keeps mechs and vehicles sharp at a low angle.", kAniso, &Options::texAnisoMechs, true),
        floatDef("TexMipBias", S::Filtering, "Texture sharpness",
                 "Below 0 picks sharper texture levels, which can shimmer; above 0 softer ones. 0 is the original.",
                 -1.0f, 1.0f, 0.25f, &Options::texMipBias, true),
        floatDef("ScreenBrightness", S::Display, "Brightness",
                 "The battlefield's brightness in stops. 0 is the original look; the interface is not changed.",
                 -2.0f, 2.0f, 0.25f, &Options::screenBrightness, true),
        floatDef("ScreenGamma", S::Display, "Gamma",
                 "Above 1 lifts the midtones and shadows without washing out the highlights. 1 is the original look.",
                 0.6f, 1.6f, 0.05f, &Options::screenGamma, true),
        choiceDef("MissileTrail", S::Effects, "Missile smoke trail",
                  "How thick the smoke behind each rocket is, with missile models on.", kTrail, &Options::missileTrail, true),
        boolDef("MissileModels", S::Effects, "Missile models",
                "Each missile of a salvo flies as a rocket with an exhaust glow, instead of one bolt.", &Options::missileModels,
                true),
        boolDef("ProceduralBeams", S::Effects, "Sharp laser beams",
                "Laser beams drawn sharp at any resolution. Off uses the original sprite beams.", &Options::proceduralBeams,
                true),
        boolDef("VfxLitParticles", S::Effects, "Lit smoke and dust", "Smoke and dust take the colour of the scene's lights.",
                &Options::vfxLitParticles, true),
        boolDef("GroundAo", S::Effects, "Ground shading",
                "Darkens hollows and crevices in the ground, and lays the shadows of buildings and trees into it.",
                &Options::groundAo, true, Applies::NextMission),
        choiceDef("ImpactDecals", S::Effects, "Impact marks",
                  "Scorch and blast marks where shots and explosions hit the ground; they fade after a minute or two. Low keeps fewer.",
                  kDecals, &Options::impactDecals, true),
        choiceDef("ShorelineLook", S::Effects, "Shoreline",
                  "How water meets the shore: foam, wet sand and shallows; Real waves adds foam running in. Needs Ground shading.",
                  kShore, &Options::shorelineLook, true),
        boolDef("SkyDome", S::Effects, "Sky dome", "Fills the sky above and below the backdrop, seen in a headset or a low camera, with colours from the mission's own sky.", &Options::skyDome,
                true),
        choiceDef("ValleyFog", S::Effects, "Valley fog", "Fog banks lying in the low ground, on the missions that have them (stock: mc2_03).",
                  kValleyFog, &Options::valleyFog, true),
        choiceDef("GroundCover", S::Effects, "Ground cover",
                  "Stones, grass and bushes on the ground near the camera, which show how big the mechs are. High reaches further and places more.",
                  kGroundCover, &Options::groundCover, true),
        choiceDef("GroundDetail", S::Effects, "Ground detail",
                  "Varies the ground across the map and tiles its detail without a visible repeat. High adds relief near the camera, lit by the sun. Stock is the original detail texture.",
                  kGroundDetail, &Options::groundDetail, true),
        choiceDef("GroundDetailReach", S::Effects, "Ground detail reach",
                  "How far from the camera High's relief reaches. Far and Farthest are for the headset's tabletop view, where the whole map is small.",
                  kGroundDetailReach, &Options::groundDetailReach, true),
        choiceDef("FootstepSound", S::Sound, "Footstep sounds",
                  "Mechs in sight are heard as they walk, louder and deeper the heavier and nearer they are. Close-up: only with the camera brought in. Wears off: a mech that keeps walking fades. Heavies only: 60 tons and up.",
                  kFootsteps, &Options::footstepSound, true),
    };
    return t;
}

Options g_current = defaultsForThisBuild();
uint32_t g_generation = 1;

}  // namespace

Options leanDefaults()
{
    Options o;
    o.texAnisoTerrain = o.texAnisoProps = o.texAnisoMechs = 2;   // 4x, as the Quest had before
    o.missileTrail = 0;
    o.missileModels = false;
    o.proceduralBeams = false;
    o.impactDecals = 0;
    o.shorelineLook = 0;
    o.valleyFog = 0;
    o.skyDome = false;
    o.groundCover = 1;
    o.groundDetail = 0;   // a second terrain pass's cost unmeasured on the hardware
    return o;
}

Options defaultsForThisBuild()
{
#ifdef MC2_GLES
    return leanDefaults();
#else
    return Options{};
#endif
}

std::span<const Def> table() { return defs(); }

const Def* find(std::string_view key)
{
    for (const Def& d : defs())
        if (d.key == key) return &d;
    return nullptr;
}

double get(const Options& o, const Def& d)
{
    return std::visit([&o](auto m) { return static_cast<double>(o.*m); }, d.field);
}

void set(Options& o, const Def& d, double value)
{
    if (!std::isfinite(value)) return;
    std::visit(Overloads{
                   [&](bool Options::* m) { o.*m = value >= 0.5; },
                   [&](int Options::* m) {
                       const double last = static_cast<double>(d.choices.size()) - 1.0;
                       o.*m = static_cast<int>(std::lround(std::clamp(value, 0.0, last)));
                   },
                   [&](float Options::* m) { o.*m = std::clamp(static_cast<float>(value), d.lo, d.hi); },
               },
               d.field);
}

std::string_view appliesNote(const Def& d)
{
    return d.applies == Applies::NextMission ? "Applies at the next mission." : "";
}

const Options& current() { return g_current; }

void setCurrent(const Options& o)
{
    if (o == g_current) return;
    g_current = o;
    ++g_generation;
}

uint32_t generation() { return g_generation; }

Grade sceneGrade(const Options& o, GradeBlend blend)
{
    if (o.screenBrightness == 0.0f && o.screenGamma == 1.0f) return {};
    return {std::exp2(o.screenBrightness / 2.2f), 1.0f / o.screenGamma, static_cast<float>(blend), 0.0f};
}

Tint particleTint(const Options& o, Tint light, bool additive)
{
    if (!o.vfxLitParticles || additive) return {};
    constexpr float strength = 0.7f;
    const auto toward = [](float c) { return 1.0f + (std::clamp(c, 0.0f, 2.0f) - 1.0f) * strength; };
    return {toward(light.r), toward(light.g), toward(light.b)};
}

float anisotropyFor(int level, float maxAniso)
{
    if (level <= 0 || maxAniso <= 1.0f) return 1.0f;
    const float wanted = std::ldexp(1.0f, std::min(level, 4));   // 2, 4, 8, 16
    return std::min(wanted, maxAniso);
}

bool anisotropyUnlimited(std::string_view renderer, std::string_view version)
{
    if (renderer.find("llvmpipe") == std::string_view::npos) return false;
    constexpr std::string_view kMesa = "Mesa ";
    const size_t at = version.find(kMesa);
    if (at == std::string_view::npos) return false;
    const char* const end = version.data() + version.size();
    int major = 0;
    int minor = 0;
    const auto a = std::from_chars(version.data() + at + kMesa.size(), end, major);
    if (a.ec != std::errc{} || a.ptr == end || *a.ptr != '.') return false;
    if (std::from_chars(a.ptr + 1, end, minor).ec != std::errc{}) return false;
    // lp_build_pmin (gallivm/lp_bld_sample.c) compared the wrong axis with the limit
    return major < 24 || (major == 24 && minor < 3);
}

}  // namespace mc2::render_options
