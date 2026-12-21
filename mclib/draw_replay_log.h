// What the last tick's object update drew, to draw again on a frame that
// runs no tick (SIM-TICK.md step 3a). On the CPU draw path an object's screen
// vertices, and every triangle count the texture manager sizes its arrays
// by, are made while the game updates it; a frame with no tick clears the
// counts and has no update to make them again. Each shape transform
// (TG_MultiShape::TransformMultiShape, with the lighting it ran under) and
// each count made outside one (weapon bolts, icons, craters) is recorded,
// in order, and replayed. Node matrices are kept per turn, so a replay in
// the same turn draws the same pose from the new camera and changes nothing
// the game reads.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mc2::sim {

template <class Transform>
class DrawReplayLog
{
public:
    // A tick's update starts: what was recorded before goes.
    void begin(long turn)
    {
        entries_.clear();
        turn_ = turn;
        recording_ = true;
    }

    void end() { recording_ = false; }

    void clear()
    {
        entries_.clear();
        turn_ = -1;
        recording_ = false;
        depth_ = 0;
    }

    // A transform starts (before enter()): recorded unless it is inside
    // another or outside a tick (a replay runs outside one)
    void noteTransform(const Transform& transform)
    {
        if (countsTriangles())
            entries_.push_back({false, transform, 0, 0});
    }

    void enter() { ++depth_; }

    void leave()
    {
        if (depth_ > 0)
            --depth_;
    }

    // True while a triangle count would be recorded
    bool countsTriangles() const { return recording_ && (depth_ == 0); }

    // True inside a transform (its own counts and nested transforms)
    bool inside() const { return depth_ > 0; }

    // Changes the transform recorded last, once it has run (what it made)
    template <class Fn>
    void amendLastTransform(Fn fn)
    {
        if (!entries_.empty() && !entries_.back().triangle)
            fn(entries_.back().transform);
    }

    void noteTriangle(uint32_t node, uint32_t flags)
    {
        if (countsTriangles())
            entries_.push_back({true, Transform{}, node, flags});
    }

    // Drops the transforms that match: their shape is being destroyed.
    template <class Matches>
    void forget(Matches matches)
    {
        entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                           [&](const Entry& e) { return !e.triangle && matches(e.transform); }),
            entries_.end());
    }

    // turns start at 1 (Mission::updatePass counts one before recording)
    bool validFor(long turn) const { return turn == turn_; }

    // The recorded transforms, in order (the poses the next tick blends from)
    template <class Fn>
    void forEachTransform(Fn fn) const
    {
        for (const Entry& e : entries_)
        {
            if (!e.triangle)
                fn(e.transform);
        }
    }

    std::size_t size() const { return entries_.size(); }

    // Not while recording: a replay runs on a frame with no tick
    template <class OnTransform, class OnTriangle>
    void replay(OnTransform onTransform, OnTriangle onTriangle) const
    {
        for (const Entry& e : entries_)
        {
            if (e.triangle)
                onTriangle(e.node, e.flags);
            else
                onTransform(e.transform);
        }
    }

private:
    struct Entry
    {
        bool triangle;
        Transform transform;
        uint32_t node;
        uint32_t flags;
    };

    std::vector<Entry> entries_;
    long turn_ = -1;
    int depth_ = 0;
    bool recording_ = false;
};

} // namespace mc2::sim
