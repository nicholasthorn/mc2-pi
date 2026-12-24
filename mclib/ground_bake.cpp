// mclib/ground_bake.cpp: the ground bake's arithmetic (ground_bake.h).
#include "ground_bake.h"

#include "load_threads.h"
#include "math/mc2_math.h"

#include <algorithm>
#include <cmath>


namespace mc2::ground_bake {

namespace {


// Bilinear at fractional sample coordinates, clamped to the field.
float sampleGrid(const Field& f, float fc, float fr)
{
    const float last = static_cast<float>(f.side - 1);
    fc = std::clamp(fc, 0.0f, last);
    fr = std::clamp(fr, 0.0f, last);
    const int c0 = static_cast<int>(fc);
    const int r0 = static_cast<int>(fr);
    const int c1 = std::min(c0 + 1, f.side - 1);
    const int r1 = std::min(r0 + 1, f.side - 1);
    const float tc = fc - static_cast<float>(c0);
    const float tr = fr - static_cast<float>(r0);
    const float top = f.at(c0, r0) + (f.at(c1, r0) - f.at(c0, r0)) * tc;
    const float bottom = f.at(c0, r1) + (f.at(c1, r1) - f.at(c0, r1)) * tc;
    return top + (bottom - top) * tr;
}

}  // namespace

Rect clip(const Field& f, Rect r)
{
    r.c0 = std::max(r.c0, 0);
    r.r0 = std::max(r.r0, 0);
    r.c1 = std::min(r.c1, f.side);
    r.r1 = std::min(r.r1, f.side);
    return r;
}

namespace {

float cross2(glm::vec2 a, glm::vec2 b) { return a.x * b.y - a.y * b.x; }

// One box pass of the given radius, from src into dst, over rect; the window
// is clamped at the field's edges and averaged over the samples it holds.
void boxPass(const Field& src, Field& dst, int radius, const Rect& rect, unsigned helpers)
{
    // horizontal sums into a strip, then vertical
    const Rect rows = clip(src, Rect{rect.c0, rect.r0 - radius, rect.c1, rect.r1 + radius});
    const int width = rect.c1 - rect.c0;
    std::vector<float> strip(static_cast<size_t>(width) * static_cast<size_t>(rows.r1 - rows.r0));
    parallelFor(helpers, rows.r1 - rows.r0, [&](int first, int last) {
    for (int r = rows.r0 + first; r < rows.r0 + last; r++)
        for (int c = rect.c0; c < rect.c1; c++) {
            const int a = std::max(c - radius, 0);
            const int b = std::min(c + radius, src.side - 1);
            float sum = 0.0f;
            for (int k = a; k <= b; k++) sum += src.at(k, r);
            strip[static_cast<size_t>(r - rows.r0) * static_cast<size_t>(width) + static_cast<size_t>(c - rect.c0)] =
                sum / static_cast<float>(b - a + 1);
        }
    });
    parallelFor(helpers, rect.r1 - rect.r0, [&](int first, int last) {
    for (int r = rect.r0 + first; r < rect.r0 + last; r++)
        for (int c = rect.c0; c < rect.c1; c++) {
            const int a = std::max(r - radius, rows.r0);
            const int b = std::min(r + radius, rows.r1 - 1);
            float sum = 0.0f;
            for (int k = a; k <= b; k++)
                sum += strip[static_cast<size_t>(k - rows.r0) * static_cast<size_t>(width) + static_cast<size_t>(c - rect.c0)];
            dst.at(c, r) = sum / static_cast<float>(b - a + 1);
        }
    });
}

}  // namespace

Field::Field(int side_, float originX_, float originY_, float step_, float fill)
    : side(side_), originX(originX_), originY(originY_), step(step_),
      v(static_cast<size_t>(side_) * static_cast<size_t>(side_), fill)
{
}

float Field::sample(float x, float y) const
{
    return sampleGrid(*this, (x - originX) / step, (originY - y) / step);
}

Rect rectOf(const Field& f, float minX, float minY, float maxX, float maxY)
{
    Rect r;
    r.c0 = static_cast<int>(std::ceil((minX - f.originX) / f.step));
    r.c1 = static_cast<int>(std::floor((maxX - f.originX) / f.step)) + 1;
    r.r0 = static_cast<int>(std::ceil((f.originY - maxY) / f.step));
    r.r1 = static_cast<int>(std::floor((f.originY - minY) / f.step)) + 1;
    return clip(f, r);
}

Rect unite(const Rect& a, const Rect& b)
{
    if (a.empty()) return b;
    if (b.empty()) return a;
    Rect u = a;
    u.c0 = std::min(u.c0, b.c0);
    u.r0 = std::min(u.r0, b.r0);
    u.c1 = std::max(u.c1, b.c1);
    u.r1 = std::max(u.r1, b.r1);
    return u;
}

glm::vec3 normalAt(const Field& heights, float x, float y)
{
    const float s = heights.step;
    const float dx = (heights.sample(x + s, y) - heights.sample(x - s, y)) / (2.0f * s);
    const float dy = (heights.sample(x, y + s) - heights.sample(x, y - s)) / (2.0f * s);
    return glm::normalize(glm::vec3(-dx, -dy, 1.0f));
}

Field shapeAo(const Field& heights, unsigned helpers)
{
    // distances in samples, out to 16; the remaster's set
    static constexpr float kSteps[] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f};
    static constexpr int kDirections = 8;
    Field ao(heights.side, heights.originX, heights.originY, heights.step, 1.0f);
    glm::vec2 dirs[kDirections];
    for (int k = 0; k < kDirections; k++) {
        const float a = static_cast<float>(k) * mc2::math::TwoPi / kDirections;
        dirs[k] = {std::cos(a), std::sin(a)};  // in samples: columns, rows
    }
    parallelFor(helpers, heights.side, [&](int first, int last) {
    for (int r = first; r < last; r++)
        for (int c = 0; c < heights.side; c++) {
            const float fc = static_cast<float>(c), fr = static_cast<float>(r);
            const float h0 = heights.at(c, r);
            float occlusion = 0.0f;
            for (const glm::vec2 d : dirs) {
                // the ground's own slope this way: a plane hides nothing
                const float slope = (sampleGrid(heights, fc + d.x, fr + d.y) - sampleGrid(heights, fc - d.x, fr - d.y)) /
                                    (2.0f * heights.step);
                const float base = std::atan(slope);
                float horizon = 0.0f;
                for (const float s : kSteps) {
                    const float rise = sampleGrid(heights, fc + d.x * s, fr + d.y * s) - h0;
                    const float angle = std::atan(rise / (s * heights.step)) - base;
                    const float weight = 1.0f - (s / 16.0f) * (s / 16.0f) * 0.5f;
                    horizon = std::max(horizon, angle * weight);
                }
                occlusion += std::sin(std::min(horizon, mc2::math::Pi * 0.5f));
            }
            ao.at(c, r) = 1.0f - occlusion / kDirections;
        }
    });
    return ao;
}

ReliefTracer::ReliefTracer(const Field& heights, glm::vec3 toSun, float softAngle)
    : heights_(heights), soft_(std::max(softAngle, 1e-4f))
{
    const float horizontal = std::hypot(toSun.x, toSun.y);
    below_ = toSun.z <= 0.0f;
    overhead_ = horizontal < 1e-5f;
    if (!below_ && !overhead_) {
        dir_ = glm::vec2(toSun.x, toSun.y) / horizontal;
        rise_ = toSun.z / horizontal;
        sunAngle_ = std::atan(rise_);
    }
    top_ = heights.v.empty() ? 0.0f : *std::max_element(heights.v.begin(), heights.v.end());
}

float ReliefTracer::visibility(float x, float y) const
{
    if (below_) return 0.0f;
    if (overhead_) return 1.0f;
    const float h0 = heights_.sample(x, y);
    const float step = heights_.step * 0.5f;
    const float span = static_cast<float>(heights_.side) * heights_.step;
    float horizon = -mc2::math::Pi * 0.5f;
    for (float d = step; d < span * 1.5f; d += step) {
        // past the highest ground the ray cannot be blocked
        if (h0 + d * rise_ > top_ + 1.0f) break;
        const float px = x + dir_.x * d, py = y + dir_.y * d;
        if (px < heights_.originX - heights_.step || py > heights_.originY + heights_.step ||
            px > heights_.originX + span || py < heights_.originY - span)
            break;
        horizon = std::max(horizon, std::atan((heights_.sample(px, py) - h0) / d));
        if (horizon > sunAngle_ + soft_) return 0.0f;
    }
    return glm::smoothstep(0.0f, 1.0f, (sunAngle_ - horizon + soft_) / (2.0f * soft_));
}

float reliefVisibility(const Field& heights, float x, float y, glm::vec3 toSun, float softAngle)
{
    return ReliefTracer(heights, toSun, softAngle).visibility(x, y);
}

float shadowMultiplier(glm::vec3 normal, glm::vec3 toSun, float sun, float ambient)
{
    const float direct = sun * std::max(glm::dot(normal, toSun), 0.0f);
    if (direct <= 0.0f) return 1.0f;
    const float lit = std::max(ambient, 0.0f);
    return std::max(lit / (lit + direct), kShadowFloor);
}

float longShadowOpacity(float heightAboveGround, glm::vec3 toSun)
{
    if (toSun.z <= 1e-4f) return 1.0f - kLongShadowFade;
    const float reach = std::max(heightAboveGround, 0.0f) * std::hypot(toSun.x, toSun.y) / toSun.z;
    return 1.0f - kLongShadowFade * std::clamp(reach / kLongShadowReach, 0.0f, 1.0f);
}

Rect rasterShadow(Field& cover, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 toSun, float groundZ, float coverage)
{
    if (toSun.z <= 1e-3f) return {};
    const glm::vec2 slide = glm::vec2(toSun.x, toSun.y) / toSun.z;
    const glm::vec2 p[3] = {glm::vec2(a) - slide * (a.z - groundZ), glm::vec2(b) - slide * (b.z - groundZ),
                            glm::vec2(c) - slide * (c.z - groundZ)};
    const float area = cross2(p[1] - p[0], p[2] - p[0]);
    if (std::fabs(area) < 1e-6f) return {};
    glm::vec2 lo = p[0], hi = p[0];
    for (const glm::vec2& q : p) {
        lo = glm::min(lo, q);
        hi = glm::max(hi, q);
    }
    const Rect rect = rectOf(cover, lo.x, lo.y, hi.x, hi.y);
    // inside when every edge function has the triangle's sign; a hair of slack keeps shared edges covered
    const float sign = area > 0.0f ? 1.0f : -1.0f;
    const float slack = -1e-4f * std::fabs(area);
    for (int r = rect.r0; r < rect.r1; r++)
        for (int col = rect.c0; col < rect.c1; col++) {
            const glm::vec2 q = cover.world(col, r);
            if (sign * cross2(p[1] - p[0], q - p[0]) < slack || sign * cross2(p[2] - p[1], q - p[1]) < slack ||
                sign * cross2(p[0] - p[2], q - p[2]) < slack)
                continue;
            float& v = cover.at(col, r);
            v = std::max(v, coverage);
        }
    return rect;
}

Field finer(const Field& f, const Rect& rect, int factor)
{
    const int n = std::max(rect.c1 - rect.c0, rect.r1 - rect.r0) * factor;
    // the points of sample (c, r) are centred on it
    const float inset = f.step * static_cast<float>(factor - 1) / static_cast<float>(2 * factor);
    const glm::vec2 corner = f.world(rect.c0, rect.r0);
    return Field(std::max(n, 1), corner.x - inset, corner.y + inset, f.step / static_cast<float>(factor), 0.0f);
}

void meanInto(Field& f, const Field& fine, const Rect& rect, int factor)
{
    const float share = 1.0f / static_cast<float>(factor * factor);
    for (int r = rect.r0; r < rect.r1; r++)
        for (int c = rect.c0; c < rect.c1; c++) {
            float sum = 0.0f;
            const int fc = (c - rect.c0) * factor, fr = (r - rect.r0) * factor;
            for (int j = 0; j < factor; j++)
                for (int i = 0; i < factor; i++) sum += fine.at(fc + i, fr + j);
            float& v = f.at(c, r);
            v = std::max(v, std::sqrt(sum * share));
        }
}

void tentBlur(const Field& src, Field& dst, Field& scratch, int radius, const Rect& rect, unsigned helpers)
{
    const Rect inner = clip(src, rect);
    if (inner.empty()) return;
    if (radius <= 0) {
        for (int r = inner.r0; r < inner.r1; r++)
            for (int c = inner.c0; c < inner.c1; c++) dst.at(c, r) = src.at(c, r);
        return;
    }
    // the first pass also covers the margin the second reads
    const Rect outer = clip(src, Rect{inner.c0 - radius, inner.r0 - radius, inner.c1 + radius, inner.r1 + radius});
    boxPass(src, scratch, radius, outer, helpers);
    boxPass(scratch, dst, radius, inner, helpers);
}

Rect footprintAo(Field& ao, const Footprint& fp)
{
    const float cs = std::cos(fp.yaw), sn = std::sin(fp.yaw);
    // the turned box's reach on each axis, plus the ring
    const float reachX = std::fabs(cs) * fp.half.x + std::fabs(sn) * fp.half.y + fp.width;
    const float reachY = std::fabs(sn) * fp.half.x + std::fabs(cs) * fp.half.y + fp.width;
    const Rect rect = rectOf(ao, fp.centre.x - reachX, fp.centre.y - reachY, fp.centre.x + reachX, fp.centre.y + reachY);
    for (int r = rect.r0; r < rect.r1; r++)
        for (int c = rect.c0; c < rect.c1; c++) {
            const glm::vec2 d = ao.world(c, r) - fp.centre;
            // into the footprint's frame: turned back by yaw
            const glm::vec2 local(cs * d.x + sn * d.y, -sn * d.x + cs * d.y);
            const glm::vec2 out = glm::max(glm::abs(local) - fp.half, glm::vec2(0.0f));
            const float dist = glm::length(out);
            if (dist >= fp.width) continue;
            const float t = 1.0f - dist / fp.width;
            float& v = ao.at(c, r);
            v = std::min(v, 1.0f - fp.strength * t * t);
        }
    return rect;
}

Texel packTexel(float objectMul, float ao, float reliefMul, float waterDepth)
{
    const auto unit = [](float x) { return static_cast<uint8_t>(std::lround(std::clamp(x, 0.0f, 1.0f) * 255.0f)); };
    const long depth = std::clamp(std::lround(waterDepth / kDepthStep) + 128L, 0L, 255L);
    return Texel{unit(objectMul), unit(ao), unit(reliefMul), static_cast<uint8_t>(depth)};
}

float unpackDepth(uint8_t a)
{
    return (static_cast<float>(a) - 128.0f) * kDepthStep;
}

}  // namespace mc2::ground_bake
