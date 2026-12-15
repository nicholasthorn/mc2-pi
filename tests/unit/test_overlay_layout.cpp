// utils/overlay_layout.h: the overlay's units on the window.
#include "doctest.h"
#include "utils/overlay_layout.h"

using namespace overlay_layout;

TEST_SUITE_BEGIN("OverlayLayout");

TEST_CASE("the overlay is 600 units high at any resolution, with the game's shape")
{
    const int small[4] = {0, 0, 800, 600};
    const Layout a = make(800, 600, small, 800, 600);
    REQUIRE(a.valid);
    CHECK(a.width == doctest::Approx(800.0f));
    CHECK(a.height == doctest::Approx(600.0f));
    CHECK(a.scaleX == doctest::Approx(1.0f));

    const int large[4] = {0, 0, 3840, 2160};
    const Layout b = make(3840, 2160, large, 1920, 1080);   // a high-DPI window
    CHECK(b.width == doctest::Approx(1066.667f));
    CHECK(b.height == doctest::Approx(600.0f));
    CHECK(b.scaleX == doctest::Approx(3.6f));
    CHECK(b.scaleY == doctest::Approx(3.6f));
}

TEST_CASE("a window of another shape stretches the overlay as it stretches the game")
{
    // VR: the window has the headset's shape, the game's screen is 4:3
    const int vp[4] = {0, 0, 1600, 1800};
    const Layout l = make(1600, 1800, vp, 800, 600);
    CHECK(l.width == doctest::Approx(800.0f));
    CHECK(l.scaleX == doctest::Approx(2.0f));
    CHECK(l.scaleY == doctest::Approx(3.0f));
    float x = 0.0f, y = 0.0f;
    toUnits(l, 800.0f, 900.0f, x, y);
    CHECK(x == doctest::Approx(400.0f));
    CHECK(y == doctest::Approx(300.0f));
}

TEST_CASE("a phone's bars: positions start at the game's screen, not the window")
{
    // 4:3 fitted into 2000x900: 1200 wide, bars of 400
    const int vp[4] = {400, 0, 1200, 900};
    const Layout l = make(2000, 900, vp, 800, 600);
    float x = 0.0f, y = 0.0f;
    toUnits(l, 400.0f, 0.0f, x, y);
    CHECK(x == doctest::Approx(0.0f));
    toUnits(l, 1600.0f, 900.0f, x, y);
    CHECK(x == doctest::Approx(800.0f));
    CHECK(y == doctest::Approx(600.0f));
    toUnits(l, 0.0f, 0.0f, x, y);
    CHECK(x < 0.0f);                // in a bar
    CHECK(l.windowWidth * l.scaleX == doctest::Approx(2000.0f));
    CHECK(l.windowHeight * l.scaleY == doctest::Approx(900.0f));
}

TEST_CASE("the viewport's y runs up, the overlay's down")
{
    const int vp[4] = {0, 100, 800, 600};       // 100 below, 300 above
    const Layout l = make(800, 1000, vp, 800, 600);
    CHECK(l.top == doctest::Approx(300.0f));
    float x = 0.0f, y = 0.0f;
    toUnits(l, 0.0f, 300.0f, x, y);
    CHECK(y == doctest::Approx(0.0f));
}

TEST_CASE("font density: the larger scale, in quarters, from 1 to 4")
{
    Layout l;
    l.scaleX = 0.5f; l.scaleY = 0.5f;
    CHECK(fontDensity(l) == doctest::Approx(1.0f));
    l.scaleX = 1.3f;
    CHECK(fontDensity(l) == doctest::Approx(1.5f));
    l.scaleY = 2.0f;
    CHECK(fontDensity(l) == doctest::Approx(2.0f));
    l.scaleY = 9.0f;
    CHECK(fontDensity(l) == doctest::Approx(4.0f));
}

TEST_CASE("no window, or no game screen yet: not valid")
{
    const int none[4] = {0, 0, 0, 0};
    const int vp[4] = {0, 0, 800, 600};
    CHECK_FALSE(make(0, 0, none, 800, 600).valid);
    CHECK_FALSE(make(800, 600, none, 800, 600).valid);
    CHECK_FALSE(make(800, 600, vp, 0, 0).valid);
}

TEST_SUITE_END();
