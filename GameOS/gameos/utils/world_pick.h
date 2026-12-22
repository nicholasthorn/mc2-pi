#ifndef WORLD_PICK_H
#define WORLD_PICK_H

// What a pointing ray (a VR controller's, or a phone's through a finger) meets
// first in the battle: the ground, a unit or a building. The game offers each in
// turn, ground first, and the nearest stays. In the game's world: z up, its units.

namespace world_pick {

struct Hit {
    bool met = false;
    float distance = 0.0f;      // along the ray to where it meets it
    // how far along the ray to draw the pointer's dot: there too, except on a
    // unit, where it is level with the unit's centre (the ray's nearest point to
    // it), not on the pick sphere up to 7 m in front of it
    float shown = 0.0f;
    float point[3] = {0.0f, 0.0f, 0.0f};    // what to click: on the ground, or the thing's aim point
};

class Nearest {
public:
    // dir: a unit vector
    Nearest(const float origin[3], const float dir[3]);

    // height(context, x, y): the ground's height there
    void ground(float (*height)(void* context, float x, float y), void* context);
    // a unit: a sphere about it to point at, aimed at its centre
    void unit(const float centre[3], float radius);
    // something whose own shape the ray met, that far along, and where to aim at it
    void shape(float distance, const float aimAt[3]);

    const Hit& hit() const { return hit_; }

private:
    bool nearer(float distance) const { return !hit_.met || distance < hit_.distance; }

    float origin_[3];
    float dir_[3];
    Hit hit_;
};

}  // namespace world_pick

#endif  // WORLD_PICK_H
