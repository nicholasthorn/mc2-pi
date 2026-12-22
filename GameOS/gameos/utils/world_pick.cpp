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
    if(!vr_controls::rayHitsGround(origin_, dir_, height, context, 32.0f, 8000.0f, distance) || !nearer(distance))
        return;
    hit_.met = true;
    hit_.distance = hit_.shown = distance;
    for(int i = 0; i < 3; ++i)
        hit_.point[i] = origin_[i] + distance * dir_[i];
}

void Nearest::unit(const float centre[3], float radius)
{
    float distance = 0.0f;
    if(!vr_controls::rayHitsSphere(origin_, dir_, centre, radius, distance) || !nearer(distance))
        return;
    float toCentre = 0.0f;
    for(int i = 0; i < 3; ++i)
        toCentre += (centre[i] - origin_[i]) * dir_[i];
    shape(distance, centre);
    if(toCentre > distance)
        hit_.shown = toCentre;
}

void Nearest::shape(float distance, const float aimAt[3])
{
    if(!nearer(distance))
        return;
    hit_.met = true;
    hit_.distance = hit_.shown = distance;
    for(int i = 0; i < 3; ++i)
        hit_.point[i] = aimAt[i];
}

}  // namespace world_pick
