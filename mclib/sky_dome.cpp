// mclib/sky_dome.cpp: see sky_dome.h.
#include "sky_dome.h"

#include <algorithm>
#include <cmath>

#include "math/mc2_math.h"

namespace mc2::sky_dome {

namespace {

float luma(glm::vec3 c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }

glm::vec3 onSphere(float azimuth, float elevation)
{
    const float flat = std::cos(elevation);
    return {flat * std::cos(azimuth), flat * std::sin(azimuth), std::sin(elevation)};
}

void quad(std::vector<Vertex>& out, const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d)
{
    out.insert(out.end(), {a, b, c, a, c, d});
}

}  // namespace

glm::vec3 meanRows(const uint8_t* pixels, int width, int height, int channels, float v, int rows)
{
    if (!pixels || width <= 0 || height <= 0 || channels < 3 || rows <= 0) return glm::vec3(0.0f);
    const int centre = std::clamp(static_cast<int>(v * static_cast<float>(height)), 0, height - 1);
    const int first = std::clamp(centre - rows / 2, 0, std::max(height - rows, 0));
    const int last = std::min(first + rows, height);
    glm::dvec3 sum(0.0);
    for (int r = first; r < last; r++) {
        const uint8_t* p = pixels + (static_cast<size_t>(r) * static_cast<size_t>(width)) * static_cast<size_t>(channels);
        for (int x = 0; x < width; x++, p += channels) sum += glm::dvec3(p[0], p[1], p[2]);
    }
    const double count = static_cast<double>(last - first) * static_cast<double>(width);
    return glm::vec3(sum / (count * 255.0));
}

glm::vec3 zenithFor(glm::vec3 horizon, glm::vec3 fog, bool night)
{
    const float fogLuma = luma(fog);
    // the fog's hue at the horizon's brightness; a black fog has no hue to give
    const glm::vec3 hue = fogLuma > 1e-3f ? glm::min(fog * (luma(horizon) / fogLuma), glm::vec3(1.0f)) : horizon;
    const glm::vec3 zenith = glm::mix(horizon, hue, 0.5f) * 0.65f;
    return night ? zenith * 0.5f : zenith;
}

bool isNightSky(long skyNumber)
{
    return skyNumber == 5 || skyNumber == 8 || skyNumber == 20 || skyNumber == 21;
}

std::vector<Vertex> build(int segments, int rings, glm::vec3 horizon, glm::vec3 zenith, glm::vec3 below)
{
    std::vector<Vertex> out;
    if (segments < 3 || rings < 1) return out;
    const float half = mc2::math::Pi * 0.5f;
    const float capFrom = kRingTop - kOverlap;
    // elevation and colour from the nadir up; the first and last are the poles
    struct Stop { float elevation; glm::vec3 colour; };
    std::vector<Stop> stops{{-half, below}, {kRingBottom + kOverlap, below}, {0.0f, horizon}, {capFrom, horizon}};
    for (int k = 1; k <= rings; k++) {
        const float t = static_cast<float>(k) / static_cast<float>(rings);
        stops.push_back({capFrom + (half - capFrom) * t, glm::mix(horizon, zenith, t)});
    }
    auto at = [&](const Stop& stop, int s) {
        const float azimuth = mc2::math::TwoPi * static_cast<float>(s % segments) / static_cast<float>(segments);
        return Vertex{onSphere(azimuth, stop.elevation), stop.colour};
    };
    for (size_t k = 0; k + 1 < stops.size(); k++) {
        const Stop& lo = stops[k];
        const Stop& hi = stops[k + 1];
        for (int s = 0; s < segments; s++) {
            if (k == 0)                                 // a fan from the nadir
                out.insert(out.end(), {Vertex{{0.0f, 0.0f, -1.0f}, lo.colour}, at(hi, s + 1), at(hi, s)});
            else if (k + 2 == stops.size())             // a fan to the zenith
                out.insert(out.end(), {at(lo, s), at(lo, s + 1), Vertex{{0.0f, 0.0f, 1.0f}, hi.colour}});
            else
                quad(out, at(lo, s), at(lo, s + 1), at(hi, s + 1), at(hi, s));
        }
    }
    return out;
}

uint32_t toArgb(glm::vec3 colour)
{
    auto byte = [](float v) { return static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
    return 0xFF000000u | (byte(colour.r) << 16) | (byte(colour.g) << 8) | byte(colour.b);
}

}  // namespace mc2::sky_dome
