// Trains: the track as a polyline, the pose along it, and how the cars of a
// train move in a tick (code/train_track.h).
#include "doctest.h"

#include "train_track.h"

#include <cmath>
#include <limits>
#include <vector>

namespace tr = mc2::train;

namespace {

// a track east for 100, then south (y falls) for 50
tr::Track corner()
{
    return tr::Track({{0.0f, 0.0f}, {100.0f, 0.0f}, {100.0f, -50.0f}});
}

tr::Consist threeCars()
{
    tr::Consist c;
    c.cars = 3;
    c.spacing = 10.0f;
    c.acceleration = 5.0f;
    return c;
}

}  // namespace

TEST_SUITE("TrainTrack")
{
    TEST_CASE("rotationFor is the mover rotation whose facing vector is the direction")
    {
        // Mover::getRotationVector: rotation r faces (sin r, -cos r)
        CHECK(tr::rotationFor(0.0f, -1.0f) == doctest::Approx(0.0f));
        CHECK(tr::rotationFor(1.0f, 0.0f) == doctest::Approx(90.0f));
        CHECK(tr::rotationFor(-1.0f, 0.0f) == doctest::Approx(-90.0f));
        CHECK(std::fabs(tr::rotationFor(0.0f, 1.0f)) == doctest::Approx(180.0f));
        for (float r : {-170.0f, -45.0f, 10.0f, 135.0f})
        {
            const float rad = r * 3.14159265f / 180.0f;
            CHECK(tr::rotationFor(std::sin(rad), -std::cos(rad)) == doctest::Approx(r).epsilon(0.001));
        }
    }

    TEST_CASE("a track needs two different points")
    {
        CHECK_FALSE(tr::Track().usable());
        CHECK_FALSE(tr::Track({{5.0f, 5.0f}}).usable());
        CHECK_FALSE(tr::Track({{5.0f, 5.0f}, {5.0f, 5.0f}}).usable());
        CHECK(tr::Track({{5.0f, 5.0f}, {6.0f, 5.0f}}).usable());
        CHECK(tr::Track().length() == 0.0f);
    }

    TEST_CASE("repeated and non-finite points are dropped")
    {
        const float nan = std::nanf("");
        const tr::Track t({{0.0f, 0.0f}, {0.0f, 0.0f}, {nan, 1.0f}, {30.0f, 40.0f}, {30.0f, 40.0f}});
        CHECK(t.points().size() == 2);
        CHECK(t.length() == doctest::Approx(50.0f));
    }

    TEST_CASE("a step too small to lengthen the track, or too long to measure, is dropped")
    {
        // 0.0005 beside 20000 is below a float's step: the leg would have no length
        const tr::Track t({{0.0f, 0.0f}, {20000.0f, 0.0f}, {20000.0f, 0.0005f}});
        CHECK(t.points().size() == 2);
        const tr::Pose end = t.poseAt(t.length());
        CHECK(end.at.x == doctest::Approx(20000.0f));
        CHECK(end.at.y == doctest::Approx(0.0f));
        CHECK(end.rotation == doctest::Approx(90.0f));

        const tr::Track far({{-3.0e38f, 0.0f}, {3.0e38f, 0.0f}, {3.0e38f, 10.0f}});
        CHECK(std::isfinite(far.length()));
        CHECK(std::isfinite(far.poseAt(far.length()).at.x));
    }

    TEST_CASE("length is the sum of the legs")
    {
        CHECK(corner().length() == doctest::Approx(150.0f));
    }

    TEST_CASE("poseAt walks the legs and faces along each")
    {
        const tr::Track t = corner();
        tr::Pose p = t.poseAt(25.0f);
        CHECK(p.at.x == doctest::Approx(25.0f));
        CHECK(p.at.y == doctest::Approx(0.0f));
        CHECK(p.rotation == doctest::Approx(90.0f));

        p = t.poseAt(120.0f);
        CHECK(p.at.x == doctest::Approx(100.0f));
        CHECK(p.at.y == doctest::Approx(-20.0f));
        CHECK(p.rotation == doctest::Approx(0.0f));
    }

    TEST_CASE("poseAt holds the ends: before the start and past the end")
    {
        const tr::Track t = corner();
        tr::Pose p = t.poseAt(-40.0f);
        CHECK(p.at.x == doctest::Approx(0.0f));
        CHECK(p.at.y == doctest::Approx(0.0f));
        CHECK(p.rotation == doctest::Approx(90.0f));

        p = t.poseAt(1000.0f);
        CHECK(p.at.x == doctest::Approx(100.0f));
        CHECK(p.at.y == doctest::Approx(-50.0f));
        CHECK(p.rotation == doctest::Approx(0.0f));
    }

    TEST_CASE("poseAt at a corner belongs to the leg that starts there")
    {
        const tr::Pose p = corner().poseAt(100.0f);
        CHECK(p.at.x == doctest::Approx(100.0f));
        CHECK(p.at.y == doctest::Approx(0.0f));
        CHECK(p.rotation == doctest::Approx(0.0f));
    }

    TEST_CASE("poseAt of an unusable track is the origin")
    {
        const tr::Pose p = tr::Track().poseAt(10.0f);
        CHECK(p.at.x == 0.0f);
        CHECK(p.at.y == 0.0f);
        CHECK(p.rotation == 0.0f);
    }

    TEST_CASE("nearestDistance finds the place on the track closest to a point")
    {
        const tr::Track t = corner();
        CHECK(t.nearestDistance({40.0f, 7.0f}) == doctest::Approx(40.0f));
        CHECK(t.nearestDistance({103.0f, -30.0f}) == doctest::Approx(130.0f));
        CHECK(t.nearestDistance({-50.0f, 0.0f}) == doctest::Approx(0.0f));
        CHECK(t.nearestDistance({100.0f, -500.0f}) == doctest::Approx(150.0f));
    }
}

TEST_SUITE("TrainMotion")
{
    TEST_CASE("cars sit one spacing apart behind the head")
    {
        tr::Motion m;
        m.head = 60.0f;
        CHECK(tr::carDistance(m, 0, 10.0f) == doctest::Approx(60.0f));
        CHECK(tr::carDistance(m, 2, 10.0f) == doctest::Approx(40.0f));
    }

    TEST_CASE("startHead puts the last car on the first point")
    {
        CHECK(tr::startHead(threeCars()) == doctest::Approx(20.0f));
        tr::Consist one = threeCars();
        one.cars = 1;
        CHECK(tr::startHead(one) == doctest::Approx(0.0f));
    }

    TEST_CASE("speed climbs to the target by the acceleration")
    {
        const tr::Track t = corner();
        tr::Motion m;
        m.head = 20.0f;
        m.targetSpeed = 8.0f;
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.speed == doctest::Approx(5.0f));
        CHECK(m.head == doctest::Approx(25.0f));
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.speed == doctest::Approx(8.0f));
        CHECK(m.head == doctest::Approx(33.0f));
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.speed == doctest::Approx(8.0f));
    }

    TEST_CASE("speed falls to a lower target, and through zero to reverse")
    {
        const tr::Track t = corner();
        tr::Motion m;
        m.head = 80.0f;
        m.speed = 4.0f;
        m.targetSpeed = -4.0f;
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.speed == doctest::Approx(-1.0f));
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.speed == doctest::Approx(-4.0f));
        CHECK(m.head == doctest::Approx(75.0f));
    }

    TEST_CASE("no acceleration set means the speed changes at once")
    {
        tr::Consist c = threeCars();
        c.acceleration = 0.0f;
        tr::Motion m;
        m.head = 20.0f;
        m.targetSpeed = 12.0f;
        tr::advance(m, corner(), c, 0.5f);
        CHECK(m.speed == doctest::Approx(12.0f));
        CHECK(m.head == doctest::Approx(26.0f));
    }

    TEST_CASE("the head stops at the end of the line")
    {
        const tr::Track t = corner();
        tr::Motion m;
        m.head = 148.0f;
        m.speed = 10.0f;
        m.targetSpeed = 10.0f;
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.head == doctest::Approx(150.0f));
        CHECK(m.speed == 0.0f);
        CHECK(tr::atEnd(m, t, threeCars()));
        // and stays, though the script still asks for speed
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.head == doctest::Approx(150.0f));
        CHECK(m.speed == 0.0f);
    }

    TEST_CASE("in reverse the last car stops at the start of the line")
    {
        const tr::Track t = corner();
        tr::Motion m;
        m.head = 23.0f;
        m.speed = -10.0f;
        m.targetSpeed = -10.0f;
        tr::advance(m, t, threeCars(), 1.0f);
        CHECK(m.head == doctest::Approx(20.0f));   // two cars of 10 behind it
        CHECK(m.speed == 0.0f);
        CHECK(tr::atEnd(m, t, threeCars()));
    }

    TEST_CASE("a wreck behind the train stops it backing further")
    {
        tr::Consist c = threeCars();
        c.tailStop = 40.0f;   // one spacing clear of a wreck at 30
        CHECK(tr::startHead(c) == doctest::Approx(60.0f));
        tr::Motion m;
        m.head = 65.0f;
        m.speed = -10.0f;
        m.targetSpeed = -10.0f;
        tr::advance(m, corner(), c, 1.0f);
        CHECK(m.head == doctest::Approx(60.0f));
        CHECK(m.speed == 0.0f);
    }

    TEST_CASE("a train stopped at one end can leave it the other way")
    {
        const tr::Track t = corner();
        tr::Motion m;
        m.head = 150.0f;
        m.targetSpeed = -10.0f;
        tr::Consist c = threeCars();
        c.acceleration = 0.0f;
        tr::advance(m, t, c, 1.0f);
        CHECK(m.head == doctest::Approx(140.0f));
        CHECK_FALSE(tr::atEnd(m, t, c));
    }

    TEST_CASE("a mid-line train is not at an end")
    {
        tr::Motion m;
        m.head = 75.0f;
        CHECK_FALSE(tr::atEnd(m, corner(), threeCars()));
    }

    TEST_CASE("a zero or negative step, or an unusable track, moves nothing")
    {
        tr::Motion m;
        m.head = 20.0f;
        m.speed = 5.0f;
        m.targetSpeed = 5.0f;
        tr::advance(m, corner(), threeCars(), 0.0f);
        CHECK(m.head == doctest::Approx(20.0f));
        tr::advance(m, corner(), threeCars(), -1.0f);
        CHECK(m.head == doctest::Approx(20.0f));
        tr::advance(m, tr::Track(), threeCars(), 1.0f);
        CHECK(m.head == doctest::Approx(20.0f));
    }

    TEST_CASE("pulledCars: the engine pulls the cars ahead of the first wreck")
    {
        CHECK(tr::pulledCars({true, true, true}) == 3);
        CHECK(tr::pulledCars({true, true, false, true}) == 2);
        CHECK(tr::pulledCars({true, false, true}) == 1);
        // no engine, no train
        CHECK(tr::pulledCars({false, true, true}) == 0);
        CHECK(tr::pulledCars({}) == 0);
    }

    TEST_CASE("touching: two circles on the ground")
    {
        CHECK(tr::touching({0.0f, 0.0f}, 10.0f, {15.0f, 0.0f}, 10.0f));
        CHECK(tr::touching({0.0f, 0.0f}, 10.0f, {12.0f, 12.0f}, 10.0f));
        // just apart, and exactly edge to edge, is not touching
        CHECK_FALSE(tr::touching({0.0f, 0.0f}, 10.0f, {20.0f, 0.0f}, 10.0f));
        CHECK_FALSE(tr::touching({0.0f, 0.0f}, 10.0f, {15.0f, 15.0f}, 10.0f));
        // the same place touches even with no size on one side
        CHECK(tr::touching({5.0f, 5.0f}, 0.0f, {5.0f, 5.0f}, 1.0f));
        CHECK_FALSE(tr::touching({5.0f, 5.0f}, 0.0f, {5.0f, 5.0f}, 0.0f));
    }

    TEST_CASE("touching: sizes and places that are not numbers touch nothing")
    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();
        CHECK_FALSE(tr::touching({0.0f, 0.0f}, nan, {1.0f, 0.0f}, 10.0f));
        CHECK_FALSE(tr::touching({0.0f, 0.0f}, inf, {1.0f, 0.0f}, 10.0f));
        CHECK_FALSE(tr::touching({nan, 0.0f}, 10.0f, {1.0f, 0.0f}, 10.0f));
        CHECK_FALSE(tr::touching({0.0f, 0.0f}, -5.0f, {1.0f, 0.0f}, 10.0f));
    }

    TEST_CASE("a train that rams always has an acceleration")
    {
        // as the mission says, when it says
        CHECK(tr::runningAcceleration(2.0f, 190.0f) == doctest::Approx(2.0f));
        // none given: MC1's, so a ram stops the train for more than a tick
        CHECK(tr::runningAcceleration(0.0f, 190.0f) == doctest::Approx(tr::kRamAcceleration));
        // a train that does not ram is left alone: 0 is "at once"
        CHECK(tr::runningAcceleration(0.0f, 0.0f) == 0.0f);
        CHECK(tr::runningAcceleration(3.0f, 0.0f) == doctest::Approx(3.0f));
    }

    TEST_CASE("a train stopped by a ram needs several ticks to ram again")
    {
        tr::Consist c = threeCars();
        c.acceleration = tr::runningAcceleration(0.0f, 190.0f);
        tr::Motion m;
        m.head = 20.0f;
        m.speed = 0.0f;  // just rammed
        m.targetSpeed = 10.0f;
        tr::advance(m, corner(), c, 1.0f / 30.0f);
        CHECK_FALSE(tr::rams(190.0f, m.speed, 75.0f));
    }

    TEST_CASE("rams: only a train told to, moving, and only a unit of 20 tons or more")
    {
        CHECK(tr::rams(190.0f, 8.0f, 20.0f));
        CHECK(tr::rams(190.0f, -8.0f, 75.0f));
        // off unless the mission sets a damage
        CHECK_FALSE(tr::rams(0.0f, 8.0f, 75.0f));
        CHECK_FALSE(tr::rams(-1.0f, 8.0f, 75.0f));
        // light units do not count
        CHECK_FALSE(tr::rams(190.0f, 8.0f, 19.9f));
        // a standing or creeping train rams nothing
        CHECK_FALSE(tr::rams(190.0f, 0.0f, 75.0f));
        CHECK_FALSE(tr::rams(190.0f, 0.99f, 75.0f));
        CHECK(tr::rams(190.0f, 1.0f, 75.0f));
    }
}
