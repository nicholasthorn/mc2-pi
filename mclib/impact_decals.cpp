// mclib/impact_decals.cpp: see impact_decals.h.
#include "impact_decals.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

#include "math/glm_config.h"

#include "ground_scatter.h"

namespace mc2::impact_decals {
namespace {

constexpr float kPi = 3.14159265358979f;

constexpr std::array<KindSpec, kKinds> kSpecs{{
    {4.5f, 4.5f, 0.35f, 50.0f},     // laser: a long, thin burn
    {9.0f, 9.0f, 1.0f, 45.0f},      // ballistic
    {14.0f, 14.0f, 1.0f, 60.0f},    // PPC
    {15.0f, 22.0f, 1.0f, 90.0f},    // missile, by damage
    {40.0f, 80.0f, 1.0f, 120.0f},   // blast (deaths, mines, artillery), by radius
}};

using ground_scatter::hash32;

// value noise on a lattice, 0..1, for the art
float lattice(int x, int y, uint32_t seed)
{
    return static_cast<float>(ground_scatter::cellHash(x, y, seed) & 0xffffU) / 65535.0f;
}

float noise(float x, float y, uint32_t seed)
{
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    const float tx = glm::smoothstep(0.0f, 1.0f, x - fx), ty = glm::smoothstep(0.0f, 1.0f, y - fy);
    const float a = lattice(ix, iy, seed), b = lattice(ix + 1, iy, seed);
    const float c = lattice(ix, iy + 1, seed), d = lattice(ix + 1, iy + 1, seed);
    const float top = a + (b - a) * tx;
    return top + ((c + (d - c) * tx) - top) * ty;
}

// Noise round a circle of the given frequency: a value for an angle that
// joins up at a full turn
float around(float angle, float frequency, uint32_t seed)
{
    return noise(std::cos(angle) * frequency + 20.0f, std::sin(angle) * frequency + 20.0f, seed);
}

// One mark, in a cell's own -1..1 square: its alpha (0..1) and how much of
// it is the hot core (0..1, the brighter middle that glows while hot).
struct Texel {
    float alpha, core;
};

Texel mark(Kind k, int variant, float u, float v)
{
    const uint32_t seed = static_cast<uint32_t>(static_cast<int>(k) * 2 + variant) * 7919U + 17U;
    const float n = noise(u * 4.0f + 11.0f, v * 4.0f + 3.0f, seed) * 0.65f + noise(u * 9.0f, v * 9.0f, seed + 1U) * 0.35f;
    const float r = std::sqrt(u * u + v * v);
    const float a = std::atan2(v, u);
    // burnt ground is patchy, not a solid blot
    const float mottle = 0.7f + 0.3f * noise(u * 6.0f + 5.0f, v * 6.0f + 9.0f, seed + 3U);
    switch (k) {
        case Kind::Laser: {
            // a streak along u, ragged at its edges and ends
            // the quad is 0.35 as wide as it is long: the streak fills most of the cell's height
            // a capsule (rounded ends), thinning towards the far end
            const float along = std::max(std::fabs(u) - 0.45f, 0.0f) / 0.45f;
            const float across = std::fabs(v) / (0.7f + 0.2f * n - 0.15f * u);
            const float d = std::sqrt(along * along + across * across);
            const float alpha = 1.0f - glm::smoothstep(0.45f, 1.0f, d);
            return {alpha * mottle * (0.8f + 0.2f * variant), 1.0f - glm::smoothstep(0.0f, 0.6f, d)};
        }
        case Kind::Ballistic: {
            // a pock with a darker rim and a few chips round it
            const float rim = std::exp(-((r - 0.45f) * (r - 0.45f)) / 0.02f);
            const float pit = 1.0f - glm::smoothstep(0.3f, 0.6f, r + 0.2f * (n - 0.5f));
            const float chips = glm::smoothstep(0.72f, 0.8f, noise(u * 7.0f, v * 7.0f, seed + 5U)) * (1.0f - glm::smoothstep(0.6f, 0.95f, r));
            return {std::min(1.0f, pit * 0.7f + rim * 0.5f + chips * 0.6f), 1.0f - glm::smoothstep(0.0f, 0.35f, r)};
        }
        case Kind::Ppc: {
            // a splash: a round burn with short, uneven rays
            const float rays = glm::smoothstep(0.45f, 0.85f, around(a, 1.5f, seed + 7U));
            const float edge = 0.5f + 0.25f * rays + 0.15f * n;
            return {(1.0f - glm::smoothstep(edge - 0.3f, edge, r)) * mottle, 1.0f - glm::smoothstep(0.0f, 0.4f, r)};
        }
        case Kind::Missile: {
            // a scorch blot, broken at its edge
            const float edge = 0.6f + 0.3f * (n - 0.5f) * 2.0f;
            return {(1.0f - glm::smoothstep(edge - 0.35f, edge, r)) * mottle, 1.0f - glm::smoothstep(0.0f, 0.45f, r)};
        }
        case Kind::Blast:
        default: {
            // a big scorch with long rays thrown out of it
            // (uneven ones: noise round the circle, not a cosine, which made a star)
            const float rays = glm::smoothstep(0.4f, 0.8f, around(a, 1.2f + 0.4f * variant, seed + 7U));
            const float edge = 0.55f + 0.35f * rays + 0.1f * n;
            const float body = 1.0f - glm::smoothstep(edge - 0.35f, edge, r);
            return {body * mottle * (0.55f + 0.45f * (1.0f - glm::smoothstep(0.0f, 0.9f, r))), 1.0f - glm::smoothstep(0.0f, 0.3f, r)};
        }
    }
}

}  // namespace

const KindSpec& spec(Kind k)
{
    return kSpecs[static_cast<size_t>(k)];
}

float shotStrength(Kind k, float damage)
{
    return k == Kind::Missile ? std::clamp((damage - 3.0f) / 9.0f, 0.0f, 1.0f) : 0.0f;
}

Impact explosionMark(float radius)
{
    Impact m;
    if (radius < 20.0f) {
        m.kind = Kind::Missile;
        m.strength = std::clamp((radius - 5.0f) / 15.0f, 0.0f, 1.0f);
    } else {
        m.kind = Kind::Blast;
        m.strength = std::clamp((radius * 2.0f - 40.0f) / 40.0f, 0.0f, 1.0f);
    }
    return m;
}

bool atOrigin(float x, float y)
{
    return x == 0.0f && y == 0.0f;
}

float opacity(const Decal& d, float now)
{
    if (d.life <= 0.0f) return 0.0f;
    const float t = (now - d.born) / d.life;
    if (t <= 0.7f) return 1.0f;
    return std::clamp((1.0f - t) / 0.3f, 0.0f, 1.0f);
}

float heat(const Decal& d, float now)
{
    if (d.life <= 0.0f) return 0.0f;
    return std::clamp(1.0f - (now - d.born) / kHotSeconds, 0.0f, 1.0f);
}

uint32_t hash(float x, float y, uint32_t n)
{
    return hash32(std::bit_cast<uint32_t>(x) ^ hash32(std::bit_cast<uint32_t>(y) ^ hash32(n + 0x9e3779b9U)));
}

void Pool::resize(int capacity)
{
    slots_.assign(static_cast<size_t>(std::max(capacity, 0)), Decal{});
}

bool Pool::live(int i, float now) const
{
    const Decal& d = slots_[static_cast<size_t>(i)];
    return d.life > 0.0f && now - d.born < d.life;
}

std::optional<int> Pool::add(const Impact& hit, float now)
{
    if (slots_.empty()) return std::nullopt;
    const KindSpec& s = spec(hit.kind);

    // a live decal of the same kind within half its radius: refresh and grow it
    for (size_t i = 0; i < slots_.size(); i++) {
        Decal& d = slots_[i];
        if (d.kind != hit.kind || !live(static_cast<int>(i), now)) continue;
        const float dx = hit.x - d.x, dy = hit.y - d.y;
        const float reach = d.length * 0.25f;
        if (dx * dx + dy * dy <= reach * reach) {
            const float grown = std::min(d.length * kGrowStep, d.baseLength * kMaxGrow);
            d.width *= grown / d.length;
            d.length = grown;
            d.born = now;
            d.generation++;
            return static_cast<int>(i);
        }
    }

    // a free or expired slot, else the one with the least life left
    size_t pick = 0;
    float leastLeft = 0.0f;
    for (size_t i = 0; i < slots_.size(); i++) {
        if (!live(static_cast<int>(i), now)) {
            pick = i;
            break;
        }
        const float left = slots_[i].born + slots_[i].life - now;
        if (i == 0 || left < leastLeft) {
            leastLeft = left;
            pick = i;
        }
    }

    const uint32_t h = hash(hit.x, hit.y, count_++);
    Decal& d = slots_[pick];
    const uint32_t generation = d.generation + 1;
    d = Decal{};
    d.x = hit.x;
    d.y = hit.y;
    d.kind = hit.kind;
    d.length = s.length + (s.maxLength - s.length) * std::clamp(hit.strength, 0.0f, 1.0f);
    d.baseLength = d.length;
    d.width = d.length * s.width;
    d.angle = static_cast<float>(h & 0xffffU) / 65536.0f * 2.0f * kPi;
    d.variant = static_cast<uint8_t>((h >> 16) & 1U);
    d.born = now;
    d.life = s.life;
    d.generation = generation;
    return static_cast<int>(pick);
}

Cell atlasCell(Kind k, int variant)
{
    const int i = static_cast<int>(k) * 2 + (variant & 1);
    return {i % kCells, i / kCells};
}

std::vector<uint32_t> makeAtlas()
{
    std::vector<uint32_t> img(static_cast<size_t>(kAtlasSize) * kAtlasSize, 0u);
    const int cell = kAtlasSize / kCells;
    for (int k = 0; k < kKinds; k++)
        for (int v = 0; v < 2; v++) {
            const Cell c = atlasCell(static_cast<Kind>(k), v);
            for (int y = 1; y < cell - 1; y++)  // a clear one-texel border
                for (int x = 1; x < cell - 1; x++) {
                    // the cell's -1..1 square, a little inside so edges stay clear
                    const float u = ((static_cast<float>(x) + 0.5f) / static_cast<float>(cell) * 2.0f - 1.0f) * 1.08f;
                    const float w = ((static_cast<float>(y) + 0.5f) / static_cast<float>(cell) * 2.0f - 1.0f) * 1.08f;
                    const Texel t = mark(static_cast<Kind>(k), v, u, w);
                    const float alpha = std::clamp(t.alpha, 0.0f, 1.0f) * 0.9f;
                    // grey: the vertex colour gives the scorch its shade, and the
                    // hot glow its colour; the core is brighter so it glows first
                    const float shade = 0.55f + 0.45f * std::clamp(t.core, 0.0f, 1.0f);
                    const uint32_t a8 = static_cast<uint32_t>(std::lround(alpha * 255.0f));
                    const uint32_t g8 = static_cast<uint32_t>(std::lround(shade * 255.0f));
                    img[static_cast<size_t>(c.row * cell + y) * kAtlasSize + static_cast<size_t>(c.col * cell + x)] =
                        (a8 << 24) | (g8 << 16) | (g8 << 8) | g8;
                }
        }
    return img;
}

}  // namespace mc2::impact_decals
