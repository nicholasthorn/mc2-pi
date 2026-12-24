// code/train_track.h
//
// Trains (planning/future-features/TRAINS.md): the track and the motion along
// it, with no engine types, so the unit tests cover it
// (tests/unit/test_train_track.cpp).
//
// A track is a polyline in world units, given by the mission. A train is a
// head position measured along it (the first car, the engine) and cars that
// sit a fixed spacing behind one another on the same line. Nothing here
// steers: where a car is and which way it faces come from the distance alone,
// so a run is the same every time and a save needs only the distances.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace mc2::train {

struct Point {
    float x = 0.0f;
    float y = 0.0f;
};

// Where a car stands and the mover rotation (degrees) that faces it along the
// track.
struct Pose {
    Point at;
    float rotation = 0.0f;
};

// The mover rotation whose facing vector is (dx, dy): Mover::getRotationVector
// faces (sin r, -cos r), so 0 looks down the y axis and 90 along +x.
inline float rotationFor(float dx, float dy) {
    constexpr float kRadsToDegrees = 57.29577951f;
    return std::atan2(dx, -dy) * kRadsToDegrees;
}

class Track {
public:
    Track() = default;

    // Points that are not numbers are left out, and so is one that adds no
    // length a float can hold (a repeat of the point before, or a step too
    // small beside the track so far) or more than it can hold: every leg kept
    // has a length above 0.
    explicit Track(const std::vector<Point>& points) {
        for (const Point& p : points) {
            if (!std::isfinite(p.x) || !std::isfinite(p.y))
                continue;
            if (points_.empty()) {
                points_.push_back(p);
                starts_.push_back(0.0f);
                continue;
            }
            const float longer = length_ + std::hypot(p.x - points_.back().x, p.y - points_.back().y);
            if (!std::isfinite(longer) || !(longer > length_))
                continue;
            length_ = longer;
            points_.push_back(p);
            starts_.push_back(length_);
        }
    }

    bool usable() const { return points_.size() >= 2; }
    float length() const { return length_; }
    const std::vector<Point>& points() const { return points_; }

    // The pose a distance along the track. A distance before the start or
    // past the end is held at that end, facing along its leg.
    Pose poseAt(float distance) const {
        if (!usable())
            return {};
        const float d = std::clamp(distance, 0.0f, length_);
        // the last leg that starts at or before d (a corner belongs to the
        // leg leaving it), but never past the final leg
        std::size_t leg = static_cast<std::size_t>(
            std::upper_bound(starts_.begin(), starts_.end(), d) - starts_.begin());
        leg = std::clamp<std::size_t>(leg, 1, points_.size() - 1) - 1;
        const Point& a = points_[leg];
        const Point& b = points_[leg + 1];
        const float legLength = starts_[leg + 1] - starts_[leg];
        const float t = (d - starts_[leg]) / legLength;
        Pose pose;
        pose.at.x = a.x + (b.x - a.x) * t;
        pose.at.y = a.y + (b.y - a.y) * t;
        pose.rotation = rotationFor(b.x - a.x, b.y - a.y);
        return pose;
    }

    // The distance along the track of its place closest to a point: where a
    // unit placed by hand in the mission starts.
    float nearestDistance(Point p) const {
        float best = 0.0f;
        float bestGap = -1.0f;
        for (std::size_t leg = 0; leg + 1 < points_.size(); ++leg) {
            const Point& a = points_[leg];
            const Point& b = points_[leg + 1];
            const float dx = b.x - a.x;
            const float dy = b.y - a.y;
            const float t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
            const float gap = std::hypot(a.x + dx * t - p.x, a.y + dy * t - p.y);
            if (bestGap < 0.0f || gap < bestGap) {
                bestGap = gap;
                best = starts_[leg] + (starts_[leg + 1] - starts_[leg]) * t;
            }
        }
        return best;
    }

private:
    std::vector<Point> points_;
    std::vector<float> starts_;  // the distance at which each point is reached
    float length_ = 0.0f;
};

// What a train is made of. Lengths in world units, the acceleration in world
// units per second squared; 0 changes speed at once.
struct Consist {
    int cars = 1;
    float spacing = 0.0f;
    float acceleration = 0.0f;
    // the distance the last car cannot back past: 0, or one spacing clear of
    // a wreck left on the line behind the train
    float tailStop = 0.0f;
};

// Where a train is and how fast it goes: world units and world units a
// second. A positive speed runs towards the track's last point.
struct Motion {
    float head = 0.0f;
    float speed = 0.0f;
    float targetSpeed = 0.0f;
};

// The distance along the track of a car, 0 being the head.
inline float carDistance(const Motion& motion, int car, float spacing) {
    return motion.head - static_cast<float>(car) * spacing;
}

// The room the cars behind the head take up.
inline float tailLength(const Consist& consist) {
    return static_cast<float>(std::max(consist.cars, 1) - 1) * consist.spacing;
}

// The lowest head distance: the last car on the track's first point, or at
// the tail stop. A train starts here unless the mission says otherwise.
inline float startHead(const Consist& consist) {
    return consist.tailStop + tailLength(consist);
}

// True when the train stands at the end of the line: its head on the last
// point, or its last car as far back as it can go.
inline bool atEnd(const Motion& motion, const Track& track, const Consist& consist) {
    return motion.head >= track.length() || motion.head <= startHead(consist);
}

// One tick. The speed moves to the target by the acceleration, the head by the
// speed. At either end of the line the train stops dead and stays until the
// target speed points back down the line.
inline void advance(Motion& motion, const Track& track, const Consist& consist, float seconds) {
    if (!track.usable() || !(seconds > 0.0f))
        return;
    const float change = motion.targetSpeed - motion.speed;
    const float most = consist.acceleration > 0.0f ? consist.acceleration * seconds : std::fabs(change);
    motion.speed += std::clamp(change, -most, most);
    motion.head += motion.speed * seconds;

    const float first = std::min(startHead(consist), track.length());
    if (motion.head >= track.length() && motion.speed >= 0.0f) {
        motion.head = track.length();
        motion.speed = 0.0f;
    } else if (motion.head <= first && motion.speed <= 0.0f) {
        motion.head = first;
        motion.speed = 0.0f;
    }
}

// How many cars, counted from the head, the engine still pulls: those ahead of
// the first wreck. A wreck stays on the rails and holds everything behind it;
// with the engine (car 0) gone nothing moves.
inline int pulledCars(const std::vector<bool>& alive) {
    int pulled = 0;
    while (pulled < static_cast<int>(alive.size()) && alive[static_cast<std::size_t>(pulled)])
        ++pulled;
    return pulled;
}

// ---- ramming (a train with RamDamage set)

// MC1's rule: a unit of 20 tons or more stops a train; anything lighter does
// not count.
inline constexpr float kRamMinTons = 20.0f;
// A train slower than this (metres a second, either way) rams nothing, so one
// that was stopped by a unit and starts again strikes a few times a second at
// most, not every tick.
inline constexpr float kRamMinSpeed = 1.0f;

// The most a ram does, whatever the mission says: the blow is given in parts,
// and a number with no end would be a loop with none.
inline constexpr float kMaxRamDamage = 10000.0f;
// MC1's acceleration, metres a second squared: what a train that rams has
// when its mission gives none. With none, the train stopped by a ram would be
// back at full speed the next tick and ram again every tick.
inline constexpr float kRamAcceleration = 5.0f;

// The acceleration a train runs with, metres a second squared.
inline float runningAcceleration(float acceleration, float ramDamage) {
    return (ramDamage > 0.0f && !(acceleration > 0.0f)) ? kRamAcceleration : acceleration;
}

// True when two circles on the ground meet. Nothing meets a radius or a
// place that is not a number.
inline bool touching(Point a, float radiusA, Point b, float radiusB) {
    const float reach = radiusA + radiusB;
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float apart = dx * dx + dy * dy;
    if (!std::isfinite(reach) || !std::isfinite(apart) || radiusA < 0.0f || radiusB < 0.0f)
        return false;
    return apart < reach * reach;
}

// True when a train moving at this speed (metres a second) rams a unit of
// this weight that one of its cars touches.
inline bool rams(float ramDamage, float speed, float tons) {
    return ramDamage > 0.0f && std::fabs(speed) >= kRamMinSpeed && tons >= kRamMinTons;
}

}  // namespace mc2::train
