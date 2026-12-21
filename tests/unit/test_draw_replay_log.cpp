// The redraw log for frames with no tick (mclib/draw_replay_log.h,
// SIM-TICK.md step 3a).
#include "doctest.h"

#include "../../mclib/draw_replay_log.h"

#include <string>

namespace {

struct Call
{
    int shape = 0;
    int pose = 0;
};

using Log = mc2::sim::DrawReplayLog<Call>;

std::string replayed(Log& log)
{
    std::string out;
    log.replay(
        [&](const Call& c) { out += "T" + std::to_string(c.shape) + "@" + std::to_string(c.pose) + " "; },
        [&](uint32_t node, uint32_t flags) { out += "t" + std::to_string(node) + "/" + std::to_string(flags) + " "; });
    return out;
}

} // namespace

TEST_CASE("draw replay: records a tick's transforms and counts in order")
{
    Log log;
    log.begin(7);
    log.noteTransform({1, 10});
    log.noteTriangle(5, 2);
    log.noteTransform({2, 20});
    log.end();
    CHECK(log.size() == 3);
    CHECK(replayed(log) == "T1@10 t5/2 T2@20 ");
    // a frame with no tick may come more than once
    CHECK(replayed(log) == "T1@10 t5/2 T2@20 ");
}

TEST_CASE("draw replay: what a transform counts or calls inside it is not recorded")
{
    Log log;
    log.begin(1);
    log.noteTransform({1, 1});
    log.enter();
    CHECK_FALSE(log.countsTriangles());
    log.noteTriangle(9, 9);         // the shape's own triangles
    log.noteTransform({3, 3});      // a model drawn in its place
    log.leave();
    CHECK(log.countsTriangles());
    log.noteTriangle(4, 0);         // an icon or a bolt, counted by itself
    log.end();
    CHECK(replayed(log) == "T1@1 t4/0 ");
}

TEST_CASE("draw replay: nothing is recorded outside a tick or while replaying")
{
    Log log;
    log.noteTransform({1, 1});
    log.noteTriangle(1, 1);
    CHECK_FALSE(log.countsTriangles());
    CHECK(log.size() == 0);

    log.begin(1);
    log.noteTransform({1, 1});
    log.end();
    std::string out;
    log.replay(
        [&](const Call&) {
            // the replayed transform calls back in, as TransformMultiShape does
            log.noteTransform({2, 2});
            log.enter();
            log.noteTriangle(8, 8);
            log.leave();
            CHECK_FALSE(log.countsTriangles());
            log.noteTriangle(8, 8);
            out += "T";
        },
        [&](uint32_t, uint32_t) { out += "t"; });
    CHECK(out == "T");
    CHECK(log.size() == 1);
}

TEST_CASE("draw replay: a new tick starts a new record")
{
    Log log;
    log.begin(1);
    log.noteTransform({1, 1});
    log.end();
    log.begin(2);
    log.noteTransform({2, 2});
    log.end();
    CHECK(replayed(log) == "T2@2 ");
}

TEST_CASE("draw replay: a shape destroyed after the tick is dropped")
{
    Log log;
    log.begin(1);
    log.noteTransform({1, 1});
    log.noteTriangle(3, 3);
    log.noteTransform({2, 2});
    log.noteTransform({1, 4});
    log.end();
    log.forget([](const Call& c) { return c.shape == 1; });
    CHECK(replayed(log) == "t3/3 T2@2 ");
}

TEST_CASE("draw replay: the recorded transforms can be walked")
{
    Log log;
    log.begin(1);
    log.noteTransform({1, 1});
    log.noteTriangle(7, 7);
    log.noteTransform({2, 2});
    log.end();
    std::string out;
    log.forEachTransform([&](const Call& c) { out += std::to_string(c.shape); });
    CHECK(out == "12");
}

TEST_CASE("draw replay: only on the turn it was recorded in")
{
    Log log;
    log.begin(5);
    log.noteTransform({1, 1});
    log.end();
    CHECK(log.validFor(5));
    CHECK_FALSE(log.validFor(6));
    log.clear();
    CHECK_FALSE(log.validFor(5));
    CHECK(log.size() == 0);
}

TEST_CASE("draw replay: inside a transform, and its fingerprint kept as it ends")
{
    Log log;
    log.begin(3);
    CHECK_FALSE(log.inside());
    log.noteTransform({1, 0});
    log.enter();
    CHECK(log.inside());
    log.noteTransform({5, 5});      // nested: not recorded, so not amended
    log.leave();
    CHECK_FALSE(log.inside());
    // MC2_REPLAY_CHECK keeps what the transform made in its own record
    log.amendLastTransform([](Call& c) { c.pose = 42; });
    log.end();
    CHECK(replayed(log) == "T1@42 ");
}

TEST_CASE("draw replay: a count recorded last is not amended as a transform")
{
    Log log;
    log.begin(4);
    log.noteTransform({1, 1});
    log.noteTriangle(7, 0);
    log.amendLastTransform([](Call& c) { c.pose = 99; });
    log.end();
    CHECK(replayed(log) == "T1@1 t7/0 ");
    Log empty;
    empty.amendLastTransform([](Call& c) { c.pose = 99; });  // nothing to amend
    CHECK(empty.size() == 0);
}
