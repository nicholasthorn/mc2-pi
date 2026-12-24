// The draw counts a further tick of a frame starts from (draw_count_mark.h).
#include "doctest.h"

#include "draw_count_mark.h"

#include <array>

namespace {

struct Node
{
    unsigned texture = 0;
    long count = 0;
};

using Mark = mc2::sim::DrawCountMark<Node, long, &Node::count>;

} // namespace

TEST_SUITE("DrawCountMark")
{
    TEST_CASE("three ticks in a frame count as the last one alone")
    {
        std::array<Node, 4> nodes{};
        nodes[0] = {7, 300}; // the frame part's: the terrain
        std::size_t used = 1;

        Mark mark;
        mark.mark(nodes.data(), used);
        for (int tick = 0; tick < 3; ++tick)
        {
            if (tick > 0)
                mark.rewind(nodes.data(), used);
            nodes[0].count += 30; // objects sharing the terrain's texture
            nodes[1].texture = 9;
            nodes[1].count += 60;
            used = 2;
        }
        CHECK(nodes[0].count == 330);
        CHECK(nodes[1].count == 60);
    }

    TEST_CASE("a node taken since the mark keeps its texture and counts nothing")
    {
        std::array<Node, 2> nodes{};
        Mark mark;
        mark.mark(nodes.data(), 0);
        nodes[0] = {5, 12};
        mark.rewind(nodes.data(), 1);
        CHECK(nodes[0].texture == 5);
        CHECK(nodes[0].count == 0);
    }

    TEST_CASE("a new mark forgets the frame before")
    {
        std::array<Node, 2> nodes{{{1, 10}, {2, 20}}};
        Mark mark;
        mark.mark(nodes.data(), 2);
        nodes = {{{1, 5}, {2, 0}}};
        mark.mark(nodes.data(), 1);
        nodes[0].count = 99;
        nodes[1].count = 99;
        mark.rewind(nodes.data(), 2);
        CHECK(nodes[0].count == 5);
        CHECK(nodes[1].count == 0);
    }
}
