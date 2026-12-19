// mclib/valley_fog.cpp: see valley_fog.h.
#include "valley_fog.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace mc2::valley_fog {

namespace {

namespace gb = mc2::ground_bake;

// the fog thins out over its last 60 wu (the remaster's)
constexpr float kTopFade = 60.0f;
// it falls off with height above the floor over 35% of its thickness
constexpr float kFalloff = 0.35f;
// full from this far from the camera on (none within kNear)
constexpr float kFar = 700.0f;
// never quite opaque: the ground shows through the thickest bank
constexpr float kMaxOpacity = 0.85f;
constexpr float kLowLevel = 0.7f;

// 0..1 for a lattice point
float lattice(int x, int y)
{
    uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(y) * 0xd8163841u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return static_cast<float>(h & 0xffffu) / 65535.0f;
}

float valueNoise(float x, float y)
{
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    const float tx = glm::smoothstep(0.0f, 1.0f, x - fx), ty = glm::smoothstep(0.0f, 1.0f, y - fy);
    const float top = lattice(ix, iy) + (lattice(ix + 1, iy) - lattice(ix, iy)) * tx;
    const float bottom = lattice(ix, iy + 1) + (lattice(ix + 1, iy + 1) - lattice(ix, iy + 1)) * tx;
    return top + (bottom - top) * ty;
}

// "data/missions/MC2_03.fit" -> "mc2_03"
std::string baseName(std::string_view path)
{
    const size_t slash = path.find_last_of("/\\");
    if (slash != std::string_view::npos) path.remove_prefix(slash + 1);
    const size_t dot = path.find('.');
    if (dot != std::string_view::npos) path = path.substr(0, dot);
    std::string out(path);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

}  // namespace

std::optional<Settings> stockSettings(std::string_view missionName)
{
    // the remaster's: 220 wu thick, coverage 0.45 (its colour, a pale blue,
    // is not used: ours is drawn in the mission's fog colour)
    if (baseName(missionName) == "mc2_03") return Settings{220.0f, 0.45f};
    return std::nullopt;
}

gb::Field floorOf(const gb::Field& heights, float radius, int smooth)
{
    const int n = heights.side;
    // the lowest in a square of `reach` samples each way: along the rows, then
    // the columns (the smoothing after it hides the square's corners)
    const int reach = heights.step > 0.0f ? static_cast<int>(std::floor(radius / heights.step + 1e-4f)) : 0;
    gb::Field rows(n, heights.originX, heights.originY, heights.step, 0.0f);
    gb::Field low(n, heights.originX, heights.originY, heights.step, 0.0f);
    for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++) {
            float m = heights.at(c, r);
            for (int cc = std::max(c - reach, 0); cc <= std::min(c + reach, n - 1); cc++) m = std::min(m, heights.at(cc, r));
            rows.at(c, r) = m;
        }
    for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++) {
            float m = rows.at(c, r);
            for (int rr = std::max(r - reach, 0); rr <= std::min(r + reach, n - 1); rr++) m = std::min(m, rows.at(c, rr));
            low.at(c, r) = m;
        }
    if (smooth <= 0) return low;
    gb::Field out(n, heights.originX, heights.originY, heights.step, 0.0f);
    for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++) {
            double sum = 0.0;
            int count = 0;
            for (int rr = std::max(r - smooth, 0); rr <= std::min(r + smooth, n - 1); rr++)
                for (int cc = std::max(c - smooth, 0); cc <= std::min(c + smooth, n - 1); cc++) {
                    sum += low.at(cc, rr);
                    count++;
                }
            out.at(c, r) = static_cast<float>(sum / count);
        }
    return out;
}

float noise(float x, float y, int octaves)
{
    const float first = valueNoise(x, y);
    if (octaves < 2) return first;
    return (first + 0.5f * valueNoise(x * 2.03f + 17.0f, y * 2.03f + 31.0f)) / 1.5f;
}

float amount(const Settings& s, int level, float above, float cover, float distance)
{
    if (level <= 0 || s.thickness <= 0.0f) return 0.0f;
    const float h = std::max(above, 0.0f);
    const float density = std::exp(-h / (kFalloff * s.thickness)) * glm::smoothstep(0.0f, kTopFade, s.thickness - h);
    const float coverage = 1.0f - std::clamp(s.coverage, 0.0f, 1.0f) * (1.0f - std::clamp(cover, 0.0f, 1.0f));
    const float a = std::min(density * coverage * glm::smoothstep(kNear, kFar, distance), 1.0f) * kMaxOpacity;
    return level == 1 ? a * kLowLevel : a;
}

uint32_t addToFogByte(uint32_t fogByte, float amount)
{
    const float clear = 1.0f - std::clamp(amount, 0.0f, 1.0f);
    return static_cast<uint32_t>(std::lround(static_cast<float>(fogByte & 0xffu) * clear));
}

}  // namespace mc2::valley_fog
