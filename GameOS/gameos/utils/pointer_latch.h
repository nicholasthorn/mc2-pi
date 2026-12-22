#ifndef POINTER_LATCH_H
#define POINTER_LATCH_H

// The virtual pointer (a VR controller's ray, a finger) between input samples.
// It is set every display frame, but the game samples it only on the frames it
// runs. A press or a release in between waits, with what the pointer was over
// when it happened, and each is given to one sample, in order; the samples after
// them are the pointer as it is.

#include <array>
#include <cstddef>
#include <cstdint>

// What the pointer's ray met in the game's world, for the orders.
struct PointerWorldPoint {
    bool valid = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    int32_t unit = 0;       // the game's handle of the unit there, 0 for none
};

struct PointerSample {
    float x = 0.0f, y = 0.0f;   // drawable pixels
    uint32_t buttons = 0;
    PointerWorldPoint world;
};

class PointerLatch {
public:
    void set(const PointerSample& now)
    {
        // full: the oldest are kept, and the buttons end up as they are
        if(now.buttons != live_.buttons && count_ < waiting_.size())
            waiting_[count_++] = now;
        live_ = now;
    }

    PointerSample sample()
    {
        if(count_ == 0)
            return live_;
        const PointerSample first = waiting_[0];
        --count_;
        for(size_t i = 0; i < count_; ++i)
            waiting_[i] = waiting_[i + 1];
        return first;
    }

    // The game places the cursor: what waits stays where it was.
    void move(float x, float y, const PointerWorldPoint& world)
    {
        live_.x = x;
        live_.y = y;
        live_.world = world;
    }

    // What waits was for a mission that has gone. The buttons stay as they are.
    void discard()
    {
        count_ = 0;
        live_.world = PointerWorldPoint();
    }

private:
    PointerSample live_;
    std::array<PointerSample, 8> waiting_;
    size_t count_ = 0;
};

#endif // POINTER_LATCH_H
