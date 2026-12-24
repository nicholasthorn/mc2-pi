// Where a frame's draw counts stood before a tick counted its objects, so
// another tick in the same frame starts from there (Mission::updatePass).
// Only the last tick is drawn: counts kept from the ones before it ask the
// draw pools for room nobody uses, and once a pool is full whatever asks last
// (the shadows) is not drawn that frame.
#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

namespace mc2::sim {

// Node: a draw node; Count: a pointer to its count member
template <class Node, auto Count>
class DrawCountMark
{
public:
    void mark(const Node* nodes, std::size_t used)
    {
        counts_.clear();
        for (std::size_t i = 0; i < used; ++i)
            counts_.push_back(nodes[i].*Count);
    }

    // Nodes taken since the mark stay taken, with nothing counted
    void rewind(Node* nodes, std::size_t used) const
    {
        for (std::size_t i = 0; i < used; ++i)
            nodes[i].*Count = (i < counts_.size()) ? counts_[i] : 0;
    }

private:
    std::vector<std::remove_cvref_t<decltype(std::declval<Node&>().*Count)>> counts_;
};

} // namespace mc2::sim
