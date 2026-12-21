// Drawing between ticks (SIM-TICK.md step 3b): a shape is drawn at its place
// blended between the last two ticks, the remaster's InterpPose, by the
// clock's alpha: the whole shape's place and heading, and each node's place
// in the shape (its animation frame, a torso or turret turn).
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

inline bool isJump(const glm::vec3& step)
{
    return glm::dot(step, step) > (kMaxBlendStep * kMaxBlendStep);
}

// The engine's matrix of a pose (its 3x3 and translation set on base)
inline glm::mat4 poseMatrix(const BlendPose& pose, glm::mat4 base = glm::mat4(1.0f))
{
    mc2::math::buildRotation(base, pose.rot);
    mc2::math::buildTranslation(base, pose.pos);
    return base;
}

// The pose to draw at alpha (0: the last tick but one, 1: the last tick).
// None when it is the last tick's own pose: alpha 1 or more, a jump, or the
// same pose on both ticks.
inline std::optional<BlendPose> blendPose(const BlendPose& prev, const BlendPose& cur, float alpha)
{
    if (!(alpha < 1.0f))
        return std::nullopt;
    const glm::vec3 step = cur.pos - prev.pos;
    if (isJump(step) || (glm::all(glm::equal(prev.pos, cur.pos)) && (prev.rot == cur.rot)))
        return std::nullopt;
    if (alpha < 0.0f)
        alpha = 0.0f;
    BlendPose out;
    out.pos = prev.pos + (step * alpha);
    // glm's slerp takes the shorter way round
    out.rot = glm::normalize(glm::slerp(prev.rot, cur.rot, alpha));
    return out;
}

// How far to move a point drawn at its last tick's place to draw it at
// alpha between its last two places: nothing at alpha 1 or more, or below 0
// (no blend). A shot never jumps, so there is no limit on the step.
inline glm::vec3 blendShift(const glm::vec3& prev, const glm::vec3& cur, float alpha)
{
    if (!((alpha >= 0.0f) && (alpha < 1.0f)))
        return glm::vec3(0.0f);
    return (prev - cur) * (1.0f - alpha);
}

// Where a camera following a shape puts it, from the shape's last tick's
// place, `ahead` ticks on from the tick before last: a frame's alpha plus the
// ticks it has yet to run, as the camera follows before they run, so it can
// be past the last tick. Nothing for a jump, or below 0 (no blend).
inline glm::vec3 followShift(const glm::vec3& prev, const glm::vec3& cur, float ahead)
{
    const glm::vec3 step = cur - prev;
    if (!(ahead >= 0.0f) || isJump(step))
        return glm::vec3(0.0f);
    return step * (ahead - 1.0f);
}

// A node's place in its shape: rigid (a shape's scale is on its vertices),
// its animation frame and any turn
inline BlendPose nodePose(const glm::mat4& local)
{
    return {mc2::math::getTranslation(local), mc2::math::quatFromRotation(local)};
}

// A node's place in its shape drawn at alpha between the last two ticks;
// at the tick when alpha is 1 or more, or the node jumped (a new gesture
// that moves its root far)
inline glm::mat4 blendNode(const glm::mat4& prev, const glm::mat4& cur, float alpha)
{
    const std::optional<BlendPose> blended = blendPose(nodePose(prev), nodePose(cur), alpha);
    return blended ? poseMatrix(*blended, cur) : cur;
}

} // namespace mc2::sim
