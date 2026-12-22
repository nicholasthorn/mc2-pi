#include "world_pick.h"

#include "vr_controls.h"

namespace world_pick {

Nearest::Nearest(const float origin[3], const float dir[3])
{
    for(int i = 0; i < 3; ++i) {
        origin_[i] = hit_.point[i] = origin[i];
        dir_[i] = dir[i];
    }
}

void Nearest::ground(float (*height)(void* context, float x, float y), void* context)
{
    float distance = 0.0f;
    if(!vr_controls::rayHitsGround(origin_, dir_, height, context, 32.0f, 8000.0f, distance))
        return;
    const float point[3] = {origin_[0] + distance * dir_[0], origin_[1] + distance * dir_[1],
            origin_[2] + distance * dir_[2]};
    shape(distance, point);
}

void Nearest::unit(const float centre[3], float radius)
{
    float distance = 0.0f;
    if(!vr_controls::rayHitsSphere(origin_, dir_, centre, radius, distance) || !shape(distance, centre))
        return;
    hit_.shown = 0.0f;
    for(int i = 0; i < 3; ++i)
        hit_.shown += (centre[i] - origin_[i]) * dir_[i];
}

bool Nearest::shape(float distance, const float aimAt[3])
{
    if(hit_.met && distance >= hit_.distance)
        return false;
    hit_.met = true;
    hit_.distance = hit_.shown = distance;
    for(int i = 0; i < 3; ++i)
        hit_.point[i] = aimAt[i];
    return true;
}

}  // namespace world_pick
