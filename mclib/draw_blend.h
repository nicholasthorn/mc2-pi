// Drawing between ticks (SIM-TICK.md step 3b): a shape is drawn at its place
// blended between the last two ticks, the remaster's InterpPose, by the
// clock's alpha. Only the whole shape's place and heading blend; its nodes
// (torso, animation frame) step at the tick.
#pragma once

#include "math/glm_config.h"

namespace mc2::sim {

struct BlendPose
{
    glm::vec3 pos{0.0f};
    glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
};

// Farther than this between two ticks is a jump (placed, dropped in,
// respawned): drawn where it is, not slid there
inline constexpr float kMaxBlendStep = 64.0f;

// The pose to draw at alpha (0: the last tick but one, 1: the last tick).
// False when it is the last tick's own pose: alpha 1 or more, or a jump.
inline bool blendPose(const BlendPose& prev, const BlendPose& cur, float alpha, BlendPose& out)
{
    if (!(alpha < 1.0f))
        return false;
    const glm::vec3 step = cur.pos - prev.pos;
    if (glm::dot(step, step) > (kMaxBlendStep * kMaxBlendStep))
        return false;
    if (alpha < 0.0f)
        alpha = 0.0f;
    out.pos = prev.pos + (step * alpha);
    // the shorter way round
    glm::quat from = prev.rot;
    if (glm::dot(from, cur.rot) < 0.0f)
        from = -from;
    out.rot = glm::normalize(glm::slerp(from, cur.rot, alpha));
    return true;
}

} // namespace mc2::sim
