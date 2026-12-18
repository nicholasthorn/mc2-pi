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
        valid_ = true;
        recording_ = true;
        refresh();
    }

    void end()
    {
        recording_ = false;
        refresh();
    }

    void clear()
    {
        entries_.clear();
        valid_ = false;
        recording_ = false;
        replaying_ = false;
        depth_ = 0;
        refresh();
    }

    // A transform starts (before enter()): recorded unless it is inside
    // another, outside a tick, or a replay's own.
    void noteTransform(const Transform& transform)
    {
        if (countsTriangles_)
            entries_.push_back({false, transform, 0, 0});
    }

    void enter()
    {
        ++depth_;
        refresh();
    }

    void leave()
    {
        if (depth_ > 0)
            --depth_;
        refresh();
    }

    // True while a triangle count would be recorded: the caller's fast check.
    bool countsTriangles() const { return countsTriangles_; }

    void noteTriangle(uint32_t node, uint32_t flags)
    {
        if (countsTriangles_)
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

    bool validFor(long turn) const { return valid_ && (turn == turn_); }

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

    template <class OnTransform, class OnTriangle>
    void replay(OnTransform onTransform, OnTriangle onTriangle)
    {
        replaying_ = true;
        refresh();
        for (const Entry& e : entries_)
        {
            if (e.triangle)
                onTriangle(e.node, e.flags);
            else
                onTransform(e.transform);
        }
        replaying_ = false;
        refresh();
    }

private:
    struct Entry
    {
        bool triangle;
        Transform transform;
        uint32_t node;
        uint32_t flags;
    };

    void refresh() { countsTriangles_ = recording_ && (depth_ == 0) && !replaying_; }

    std::vector<Entry> entries_;
    long turn_ = 0;
    int depth_ = 0;
    bool valid_ = false;
    bool recording_ = false;
    bool replaying_ = false;
    bool countsTriangles_ = false;
};

} // namespace mc2::sim
