// Drawing between ticks (SIM-TICK.md step 3b): a shape is drawn at its place
// blended between the last two ticks, the remaster's InterpPose, by the
// clock's alpha. Only the whole shape's place and heading blend; its nodes
// (torso, animation frame) step at the tick.
#pragma once

#include "math/glm_config.h"
#include "math/mc2_xform.h"

#include <optional>

namespace mc2::sim {

struct BlendPose
{
    glm::vec3 pos{0.0f};
    glm::quat rot = mc2::math::quatXYZW(0.0f, 0.0f, 0.0f, 1.0f);
};

// Farther than this between two ticks is a jump (placed, dropped in,
// respawned): drawn where it is, not slid there
inline constexpr float kMaxBlendStep = 64.0f;

// The pose to draw at alpha (0: the last tick but one, 1: the last tick).
// None when it is the last tick's own pose: alpha 1 or more, or a jump.
inline std::optional<BlendPose> blendPose(const BlendPose& prev, const BlendPose& cur, float alpha)
{
    if (!(alpha < 1.0f))
        return std::nullopt;
    const glm::vec3 step = cur.pos - prev.pos;
    if (glm::dot(step, step) > (kMaxBlendStep * kMaxBlendStep))
        return std::nullopt;
    if (alpha < 0.0f)
        alpha = 0.0f;
    BlendPose out;
    out.pos = prev.pos + (step * alpha);
    // glm's slerp takes the shorter way round
    out.rot = glm::normalize(glm::slerp(prev.rot, cur.rot, alpha));
    return out;
}

} // namespace mc2::sim
