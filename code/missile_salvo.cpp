// code/missile_salvo.cpp: see missile_salvo.h.
#include "missile_salvo.h"

#include "math/mc2_math.h"
#include "math/mc2_xform.h"
#include "utils/mod_layers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <string>

namespace mc2::missile_salvo {
namespace {

bool has(const std::string& s, std::string_view word) { return s.find(word) != std::string::npos; }

// A small integer hash: the same seed gives the same shot every time.
uint32_t mix(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

// -1..1 from a seed and a salt
float signedUnit(uint32_t seed, uint32_t salt)
{
    return static_cast<float>(mix(seed * 0x9e3779b9u + salt) & 0xffffu) / 32767.5f - 1.0f;
}

}  // namespace

std::string_view meshName(Launcher l)
{
    switch (l) {
    case Launcher::Lrm: return "mcl_mc_lrmrack";
    case Launcher::ClanLrm: return "mcl_mc_clanlrmrack";
    case Launcher::Swarm: return "mcl_mc_swarmlrmrack";
    case Launcher::Srm: return "mcl_mc_srmpack";
    case Launcher::StreakSrm: return "mcl_mc_streaksrmpack";
    case Launcher::ClanStreakSrm: return "mcl_mc_clanstreaksrmpack";
    case Launcher::Thunderbolt: return "mcl_mc_thunderboltmissile";
    }
    return {};
}

bool launcherFor(std::string_view weaponName, Launcher& out)
{
    const std::string n = mod_layers::lower(std::string(weaponName));
    const bool clan = has(n, "clan");
    if (has(n, "thunderbolt") || has(n, "arrow")) out = Launcher::Thunderbolt;
    else if (has(n, "streak")) out = clan ? Launcher::ClanStreakSrm : Launcher::StreakSrm;
    else if (has(n, "srm")) out = Launcher::Srm;
    else if (has(n, "swarm")) out = Launcher::Swarm;
    else if (has(n, "lrm") || has(n, "mrm")) out = clan ? Launcher::ClanLrm : Launcher::Lrm;
    else return false;
    return true;
}

int rocketsFor(std::string_view weaponName)
{
    const std::string n = mod_layers::lower(std::string(weaponName));
    Launcher launcher = Launcher::Lrm;
    if (launcherFor(n, launcher) && launcher == Launcher::Thunderbolt) return 1;
    // the first number in the name: "LRM 20", "SRM6"
    for (size_t i = 0; i < n.size(); ++i) {
        if (std::isdigit(static_cast<unsigned char>(n[i]))) {
            int value = 0;
            while (i < n.size() && std::isdigit(static_cast<unsigned char>(n[i])) && value < 1000)
                value = value * 10 + (n[i++] - '0');
            return std::clamp(value, 1, kMaxRockets);
        }
    }
    if (has(n, "mrm")) return 10;
    if (has(n, "lrm")) return 5;
    if (has(n, "srm")) return 2;
    return 1;
}

float progress(const Flight& f)
{
    const glm::vec2 whole(f.aim.x - f.launch.x, f.aim.y - f.launch.y);
    const glm::vec2 done(f.bolt.x - f.launch.x, f.bolt.y - f.launch.y);
    const float length2 = glm::dot(whole, whole);
    if (length2 < 1e-4f) return 1.0f;
    return std::clamp(glm::dot(done, whole) / length2, 0.0f, 1.0f);
}

namespace {

// rocketAt, and the heading only when asked (the trail's puffs need none)
Rocket place(const Flight& f, int i, float s, bool heading)
{
    const int n = std::max(f.rockets, 1);
    // a ripple: rocket i leaves at delay * i, and catches up by the end
    const float delay = n > 1 ? std::min(0.25f / static_cast<float>(n - 1), 0.03f) : 0.0f;
    const float start = delay * static_cast<float>(i);
    Rocket r;
    if (s < start) {
        r.position = f.launch;
        r.launched = false;
        return r;
    }
    r.launched = true;
    const float t = start >= 1.0f ? 1.0f : std::clamp((s - start) / (1.0f - start), 0.0f, 1.0f);

    const glm::vec3 path = f.aim - f.launch;
    const float range = glm::length(glm::vec2(path.x, path.y));

    // a frame round the line of flight: across it on the ground, and up
    glm::vec3 along = range > 1e-3f ? mc2::math::divide(glm::vec3(path.x, path.y, 0.0f), range) : glm::vec3(1.0f, 0.0f, 0.0f);
    const glm::vec3 across(-along.y, along.x, 0.0f);
    const glm::vec3 up(0.0f, 0.0f, 1.0f);

    // each rocket's own spread, the same every frame of this shot
    const uint32_t seed = mix(f.seed) + static_cast<uint32_t>(i) * 0x632be5abu;
    const float side = signedUnit(seed, 1u);
    const float lift = 0.5f + 0.5f * signedUnit(seed, 2u);
    const float weavePhase = 3.14159265f * signedUnit(seed, 3u);

    // the salvo opens out after launch and closes again on the target
    const auto opening = [](float at) { return at * (1.0f - at) * (1.0f - at) * 6.75f; };    // 0 at both ends, 1 at 1/3
    const float open = opening(t);
    const float spread = std::clamp(range * 0.04f, 2.0f, 12.0f);
    // a long shot arcs; a short one stays low
    const float apex = std::clamp(range * 0.12f, 3.0f, 60.0f) * (0.75f + 0.5f * lift);
    // the rocket's line without its weave and lift: what it heads along
    const auto smooth = [&](float at) {
        return f.launch + path * at + across * (side * spread * opening(at)) + up * (4.0f * apex * at * (1.0f - at));
    };
    const float weave = 0.6f * std::sin(weavePhase + t * 18.0f) * open;

    r.position = smooth(t) + across * weave + up * (lift * spread * 0.4f * open);
    // and steers onto the bolt as it lands
    const float settle = t * t * t;
    r.position = glm::mix(r.position, f.bolt, settle * settle);

    if (heading) {
        // the slope of the path here
        const glm::vec3 d = smooth(std::min(t + 0.01f, 1.0f)) - smooth(t);
        r.heading = glm::length(d) > 1e-5f ? glm::normalize(d) : along;
    }
    return r;
}

}  // namespace

Rocket rocketAt(const Flight& f, int i, float s) { return place(f, i, s, true); }

TrailLook trailLook(int missileTrail)
{
    switch (std::clamp(missileTrail, 0, 2)) {
    case 0: return {3.0f, 1.6f, 0.012f};
    case 1: return {1.3f, 1.2f, 0.016f};
    default: return {0.6f, 0.9f, 0.02f};
    }
}

int trailPuffs(const Flight& f, int i, float s, float flightSeconds, const TrailLook& look, Puff* out, int max)
{
    if (!out || max <= 0 || look.spacing <= 0.0f || look.life <= 0.0f)
        return 0;
    const float secondsPerPuff = look.spacing * std::max(flightSeconds, 0.0f);
    int count = 0;
    for (int k = 1; count < max; ++k) {
        const float sk = s - look.spacing * static_cast<float>(k);
        const float age = secondsPerPuff * static_cast<float>(k);
        if (sk <= 0.0f || age >= look.life)
            break;
        const Rocket r = place(f, i, sk, false);
        if (!r.launched)
            break;
        const float fade = 1.0f - age / look.life;
        Puff& p = out[count++];
        p.position = r.position;
        // a puff swells quickly at first, then hardly at all
        p.radius = 0.5f * (1.0f + look.growth * (1.0f - std::exp(-age / 0.45f)));
        p.alpha = 0.6f * fade * std::sqrt(fade);
    }
    return count;
}

std::span<const int> rocketParts(Launcher l)
{
    // found by matching the remaster's cut meshes to the stock ones' parts
    static constexpr std::array<int, 3> lrm{1, 6, 7};
    static constexpr std::array<int, 3> clanLrm{1, 6, 18};
    static constexpr std::array<int, 3> swarm{1, 6, 13};
    static constexpr std::array<int, 2> srm{0, 3};
    switch (l) {
    case Launcher::Lrm: return lrm;
    case Launcher::ClanLrm: return clanLrm;
    case Launcher::Swarm: return swarm;
    case Launcher::Srm:
    case Launcher::StreakSrm:
    case Launcher::ClanStreakSrm: return srm;
    case Launcher::Thunderbolt: return {};
    }
    return {};
}

float rocketScale(Launcher l)
{
    // the remaster's: a rocket reads at the size of one launcher tube
    constexpr float rocket = 0.084f;
    switch (l) {
    case Launcher::StreakSrm:
    case Launcher::ClanStreakSrm: return 2.4f * rocket;
    case Launcher::Thunderbolt: return 1.5f * rocket;
    default: return 2.0f * rocket;
    }
}

std::vector<uint32_t> partTriangles(std::span<const glm::vec3> corners, std::span<const int> parts)
{
    const size_t triangles = corners.size() / 3;
    std::vector<uint32_t> out;
    if (parts.empty()) {
        out.resize(triangles);
        std::iota(out.begin(), out.end(), 0u);
        return out;
    }

    // join corners at the same place: each takes the first corner there
    const size_t n = triangles * 3;
    struct Corner {
        std::array<long, 3> at;     // in millimetres
        uint32_t index;
    };
    std::vector<Corner> keys(n);
    for (size_t c = 0; c < n; ++c)
        keys[c] = {{std::lround(corners[c].x * 1000.0f), std::lround(corners[c].y * 1000.0f), std::lround(corners[c].z * 1000.0f)},
                   static_cast<uint32_t>(c)};
    std::stable_sort(keys.begin(), keys.end(), [](const Corner& a, const Corner& b) { return a.at < b.at; });
    std::vector<uint32_t> parent(n);
    for (size_t k = 0; k < n;) {
        size_t m = k;
        while (m < n && keys[m].at == keys[k].at)
            ++m;
        for (size_t j = k; j < m; ++j)
            parent[keys[j].index] = keys[k].index;
        k = m;
    }
    auto find = [&](uint32_t a) {
        while (parent[a] != a) {
            parent[a] = parent[parent[a]];
            a = parent[a];
        }
        return a;
    };
    for (size_t t = 0; t < triangles; ++t)
        for (size_t k = 0; k < 2; ++k)
            parent[find(static_cast<uint32_t>(t * 3 + k))] = find(static_cast<uint32_t>(t * 3 + k + 1));

    // the parts, in the order they first appear, then largest first
    std::vector<uint32_t> roots;
    std::vector<std::vector<uint32_t>> groups;
    for (size_t t = 0; t < triangles; ++t) {
        const uint32_t r = find(static_cast<uint32_t>(t * 3));
        const auto it = std::find(roots.begin(), roots.end(), r);
        if (it == roots.end()) {
            roots.push_back(r);
            groups.emplace_back();
            groups.back().push_back(static_cast<uint32_t>(t));
        } else {
            groups[static_cast<size_t>(it - roots.begin())].push_back(static_cast<uint32_t>(t));
        }
    }
    std::vector<size_t> order(groups.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return groups[a].size() > groups[b].size(); });
    for (const int part : parts)
        if (part >= 0 && static_cast<size_t>(part) < order.size())
            out.insert(out.end(), groups[order[static_cast<size_t>(part)]].begin(), groups[order[static_cast<size_t>(part)]].end());
    std::sort(out.begin(), out.end());
    return out;
}

glm::quat noseAlong(const glm::vec3& heading)
{
    using mc2::math::at;
    // the engine's axes: x the other way, y up, z the game's y
    glm::vec3 nose(-heading.x, heading.z, heading.y);
    if (glm::length(nose) < 1e-6f)
        nose = glm::vec3(-1.0f, 0.0f, 0.0f);
    nose = glm::normalize(nose);
    // the engine's matrices take row vectors: row i is where axis i goes. The
    // mesh's x goes against the nose, its y as near up as the nose allows.
    const glm::vec3 x = -nose;
    glm::vec3 y = glm::vec3(0.0f, 1.0f, 0.0f) - x * x.y;
    if (glm::length(y) < 1e-4f)
        y = glm::vec3(0.0f, 0.0f, 1.0f) - x * x.z;
    y = glm::normalize(y);
    const glm::vec3 z = glm::cross(x, y);
    glm::mat4 m(1.0f);
    for (int c = 0; c < 3; ++c) {
        at(m, 0, c) = x[c];
        at(m, 1, c) = y[c];
        at(m, 2, c) = z[c];
    }
    return mc2::math::quatFromRotation(m);
}

}  // namespace mc2::missile_salvo
