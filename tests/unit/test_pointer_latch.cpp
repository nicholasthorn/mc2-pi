// tests/unit/test_pointer_latch.cpp
//
// PointerLatch: a click goes to what the pointer was over when it was made,
// however many display frames the game skipped (the path worker is busy) and
// wherever the ray has gone since.

#include "doctest.h"

#include <vector>

#include "utils/pointer_latch.h"

namespace {

PointerSample over(float at, uint32_t buttons, bool world = true)
{
    PointerSample s;
    s.x = s.y = at;
    s.buttons = buttons;
    s.world = {world, at * 10.0f, at * 10.0f, 0.0f};
    return s;
}

const float A = 100.0f, B = 200.0f;

// The part of the mission interface that matters here: a press and a release
// that did not move is one move order, to the world point of the release.
struct Interface {
    std::vector<float> orders;
    bool down = false;
    float pressedAt = 0.0f;

    void update(PointerLatch& latch)
    {
        const PointerSample s = latch.sample();
        const bool nowDown = (s.buttons & 1u) != 0;
        if(nowDown && !down)
            pressedAt = s.x;
        if(!nowDown && down && s.x == pressedAt && s.world.valid)
            orders.push_back(s.world.x);
        down = nowDown;
    }
};

}  // namespace

TEST_SUITE("PointerLatch") {

TEST_CASE("a click keeps the unit it was made on, as another walks under the pointer")
{
    PointerLatch latch;
    PointerSample s = over(A, 1);
    s.world.unit = 7;
    latch.set(s);
    s.buttons = 0;
    latch.set(s);
    s.world.unit = 8;       // later frames, before the game looks
    latch.set(s);
    CHECK(latch.sample().world.unit == 7);
    CHECK(latch.sample().world.unit == 7);
    CHECK(latch.sample().world.unit == 8);
    latch.discard();
    CHECK(latch.sample().world.unit == 0);
}

TEST_CASE("a click made while the interface is skipped is one order, to where it was made")
{
    // display frames drawn between the release and the next interface update
    for(int skipped : {0, 1, 5}) {
        CAPTURE(skipped);
        PointerLatch latch;
        Interface game;
        latch.set(over(A, 0));
        game.update(latch);
        latch.set(over(A, 1));      // press over A
        latch.set(over(A, 0));      // and let go
        for(int i = 0; i < skipped; ++i)
            latch.set(over(B, 0));  // the ray moves on to B
        for(int i = 0; i < 4; ++i) {
            game.update(latch);
            latch.set(over(B, 0));
        }
        CHECK(game.orders == std::vector<float>{A * 10.0f});
    }
}

TEST_CASE("a release while the interface is skipped is where it happened, not where the ray went")
{
    PointerLatch latch;
    Interface game;
    latch.set(over(A, 1));
    game.update(latch);
    latch.set(over(A, 0));
    latch.set(over(B, 0));
    for(int i = 0; i < 3; ++i)
        game.update(latch);
    CHECK(game.orders == std::vector<float>{A * 10.0f});
}

TEST_CASE("with nothing skipped the samples are the pointer as it is")
{
    PointerLatch latch;
    for(const PointerSample& s : {over(A, 0), over(A, 1), over(B, 1), over(B, 0), over(A, 0)}) {
        latch.set(s);
        const PointerSample got = latch.sample();
        CHECK(got.x == s.x);
        CHECK(got.buttons == s.buttons);
        CHECK(got.world.x == s.world.x);
    }
}

TEST_CASE("a drag begun and moved while skipped starts where it was pressed")
{
    PointerLatch latch;
    latch.set(over(A, 1));
    latch.set(over(B, 1));
    CHECK(latch.sample().x == A);
    const PointerSample moved = latch.sample();
    CHECK(moved.x == B);
    CHECK(moved.buttons == 1u);
}

TEST_CASE("a short tap of one button during a held drag of the other")
{
    PointerLatch latch;
    latch.set(over(A, 1));
    CHECK(latch.sample().buttons == 1u);
    latch.set(over(A, 5));
    latch.set(over(A, 1));
    CHECK(latch.sample().buttons == 5u);
    CHECK(latch.sample().buttons == 1u);
    CHECK(latch.sample().buttons == 1u);
}

TEST_CASE("a click waiting when the mission changes is dropped")
{
    PointerLatch latch;
    Interface game;
    latch.set(over(A, 1));
    latch.set(over(A, 0));
    latch.discard();
    CHECK_FALSE(latch.sample().world.valid);
    for(int i = 0; i < 3; ++i)
        game.update(latch);
    CHECK(game.orders.empty());
    // the next mission's first click is its own
    latch.set(over(B, 1));
    latch.set(over(B, 0));
    for(int i = 0; i < 3; ++i)
        game.update(latch);
    CHECK(game.orders == std::vector<float>{B * 10.0f});
}

TEST_CASE("a click on the interface never brings a world point")
{
    PointerLatch latch;
    Interface game;
    latch.set(over(A, 1, false));
    latch.set(over(A, 0, false));
    latch.set(over(B, 0));          // off the panel, over the world
    for(int i = 0; i < 3; ++i)
        game.update(latch);
    CHECK(game.orders.empty());
}

TEST_CASE("more clicks than are kept still end with the buttons as they are")
{
    PointerLatch latch;
    for(int i = 0; i < 50; ++i) {
        latch.set(over(A, 1));
        latch.set(over(A, 0));
    }
    latch.set(over(B, 1));
    PointerSample s;
    for(int i = 0; i < 40; ++i)
        s = latch.sample();
    CHECK(s.x == B);
    CHECK(s.buttons == 1u);
}

}
