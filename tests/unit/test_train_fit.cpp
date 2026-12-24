// Trains in a mission file and in a save (code/train_fit.h).
#include "doctest.h"

#include "train_fit.h"

#include <cstdio>
#include <string>
#include <vector>

namespace tr = mc2::train;

namespace {

const char* kScratch = "train_fit_scratch.fit";

// The trains read back from a FIT file holding this text.
std::vector<tr::TrainSpec> readText(const std::string& text)
{
    {
        std::FILE* out = std::fopen(kScratch, "wb");
        REQUIRE(out != nullptr);
        std::fwrite(text.data(), 1, text.size(), out);
        std::fclose(out);
    }
    std::vector<tr::TrainSpec> trains;
    {
        FitIniFile fit;
        REQUIRE(fit.open(kScratch) == NO_ERR);
        trains = tr::readTrains(fit);
        fit.close();
    }
    std::remove(kScratch);
    return trains;
}

std::vector<tr::TrainSpec> roundTrip(const std::vector<tr::TrainSpec>& trains)
{
    {
        FitIniFile out;
        REQUIRE(out.create(kScratch) == NO_ERR);
        out.writeBlock("MissionSettings");
        out.writeIdLong("Other", 1);
        tr::writeTrains(out, trains);
        out.close();
    }
    std::vector<tr::TrainSpec> back;
    {
        FitIniFile fit;
        REQUIRE(fit.open(kScratch) == NO_ERR);
        back = tr::readTrains(fit);
        fit.close();
    }
    std::remove(kScratch);
    return back;
}

const char* kOneTrain =
    "FITini\n\n"
    "[Trains]\n"
    "l NumTrains = 1\n\n"
    "[Train0]\n"
    "l NumCars = 2\n"
    "l Car0 = 12\n"
    "l Car1 = 13\n"
    "f Spacing = 60.0\n"
    "f Speed = 8.5\n"
    "f Acceleration = 2.0\n"
    "l NumPoints = 3\n"
    "f Point0X = -1000.0\n"
    "f Point0Y = 500.0\n"
    "f Point1X = 0.0\n"
    "f Point1Y = 500.0\n"
    "f Point2X = 0.0\n"
    "f Point2Y = -250.0\n\n"
    "FITend\n";

std::string replaced(std::string text, const std::string& what, const std::string& with)
{
    const std::size_t at = text.find(what);
    REQUIRE(at != std::string::npos);
    return text.replace(at, what.size(), with);
}

}  // namespace

TEST_SUITE("TrainFit")
{
    TEST_CASE("a file without [Trains] has none")
    {
        CHECK(readText("FITini\n\n[Parts]\nul NumParts = 0\n\nFITend\n").empty());
    }

    TEST_CASE("a mission's train: cars, track, spacing, speed")
    {
        const auto trains = readText(kOneTrain);
        REQUIRE(trains.size() == 1);
        const tr::TrainSpec& t = trains[0];
        CHECK(t.usable());
        CHECK(t.parts == std::vector<long>{12, 13});
        REQUIRE(t.points.size() == 3);
        CHECK(t.points[0].x == doctest::Approx(-1000.0f));
        CHECK(t.points[2].y == doctest::Approx(-250.0f));
        CHECK(t.spacing == doctest::Approx(60.0f));
        CHECK(t.speed == doctest::Approx(8.5f));
        CHECK(t.acceleration == doctest::Approx(2.0f));
        CHECK(t.start < 0.0f);          // not given: where the engine's part stands
        CHECK_FALSE(t.running);
        CHECK(t.distance.empty());
    }

    TEST_CASE("a train that cannot be used keeps its number and is empty")
    {
        std::string two = replaced(kOneTrain, "l NumTrains = 1", "l NumTrains = 2");
        two = replaced(two, "[Train0]", "[Train1]");    // Train0 is missing
        const auto trains = readText(two);
        REQUIRE(trains.size() == 2);
        CHECK_FALSE(trains[0].usable());
        CHECK(trains[0].parts.empty());
        CHECK(trains[1].usable());
    }

    TEST_CASE("bad counts, parts, points and spacing are refused")
    {
        const char* bad[][2] = {
            {"l NumCars = 2", "l NumCars = 0"},
            {"l NumCars = 2", "l NumCars = 33"},
            {"l NumCars = 2", "l NumCars = 3"},           // Car2 is not there
            {"l Car1 = 13", "l Car1 = 0"},                // part 0 is no part
            {"l NumPoints = 3", "l NumPoints = 1"},
            {"l NumPoints = 3", "l NumPoints = 4"},       // Point3 is not there
            {"l NumPoints = 3", "l NumPoints = 5000"},
            {"f Point1Y = 500.0", "f Point1Why = 500.0"},
            {"f Spacing = 60.0", "f Spacing = 0.0"},
            {"f Spacing = 60.0", "f Spacing = -5.0"},
        };
        for (const auto& change : bad)
        {
            CAPTURE(change[1]);
            const auto trains = readText(replaced(kOneTrain, change[0], change[1]));
            REQUIRE(trains.size() == 1);
            CHECK_FALSE(trains[0].usable());
        }
    }

    TEST_CASE("more trains than the limit: the first sixteen")
    {
        const auto trains = readText(replaced(kOneTrain, "l NumTrains = 1", "l NumTrains = 4000"));
        CHECK(trains.size() == 16);
        CHECK(trains[0].usable());
        CHECK_FALSE(trains[15].usable());
    }

    TEST_CASE("a negative acceleration reads as none")
    {
        const auto trains = readText(replaced(kOneTrain, "f Acceleration = 2.0", "f Acceleration = -3.0"));
        REQUIRE(trains.size() == 1);
        CHECK(trains[0].acceleration == 0.0f);
    }

    TEST_CASE("RamDamage: absent is off, and a bad one is off")
    {
        REQUIRE(readText(kOneTrain).size() == 1);
        CHECK(readText(kOneTrain)[0].ramDamage == 0.0f);
        const std::string speed = "f Speed = 8.5\n";
        auto trains = readText(replaced(kOneTrain, speed, speed + "f RamDamage = 190.0\n"));
        REQUIRE(trains.size() == 1);
        CHECK(trains[0].ramDamage == doctest::Approx(190.0f));
        trains = readText(replaced(kOneTrain, speed, speed + "f RamDamage = -4.0\n"));
        REQUIRE(trains.size() == 1);
        CHECK(trains[0].ramDamage == 0.0f);
        // no end of damage is held to the most a ram does
        trains = readText(replaced(kOneTrain, speed, speed + "f RamDamage = 9000000000.0\n"));
        REQUIRE(trains.size() == 1);
        CHECK(trains[0].ramDamage == doctest::Approx(tr::kMaxRamDamage));
    }

    TEST_CASE("writeTrains writes nothing for no trains")
    {
        CHECK(roundTrip({}).empty());
    }

    TEST_CASE("a save round trip keeps the train and where its cars are")
    {
        tr::TrainSpec t;
        t.parts = {4, 5, 9};
        t.points = {{-10.5f, 20.25f}, {300.0f, 20.25f}, {300.0f, 900.0f}};
        t.spacing = 45.0f;
        t.speed = 12.0f;
        t.acceleration = 1.5f;
        t.start = 90.0f;
        t.ramDamage = 175.5f;
        t.running = true;
        t.speedNow = 7.25f;
        t.distance = {400.5f, 355.5f, 120.0f};
        t.watch = {31, 32, 40};

        const auto back = roundTrip({tr::TrainSpec{}, t});
        REQUIRE(back.size() == 2);
        CHECK_FALSE(back[0].usable());
        const tr::TrainSpec& b = back[1];
        CHECK(b.usable());
        CHECK(b.parts == t.parts);
        REQUIRE(b.points.size() == 3);
        CHECK(b.points[0].x == doctest::Approx(-10.5f));
        CHECK(b.points[2].y == doctest::Approx(900.0f));
        CHECK(b.spacing == doctest::Approx(45.0f));
        CHECK(b.speed == doctest::Approx(12.0f));
        CHECK(b.acceleration == doctest::Approx(1.5f));
        CHECK(b.start == doctest::Approx(90.0f));
        CHECK(b.ramDamage == doctest::Approx(175.5f));
        CHECK(b.running);
        CHECK(b.speedNow == doctest::Approx(7.25f));
        REQUIRE(b.distance.size() == 3);
        CHECK(b.distance[0] == doctest::Approx(400.5f));
        CHECK(b.distance[2] == doctest::Approx(120.0f));
        CHECK(b.watch == t.watch);
    }

    TEST_CASE("half a saved state is none")
    {
        std::string text = replaced(kOneTrain, "f Spacing = 60.0",
                                    "f Spacing = 60.0\nb Running = TRUE\nf SpeedNow = 3.0\n"
                                    "f Car0Distance = 200.0\nl Car0Watch = 7\nf Car1Distance = 140.0");
        const auto trains = readText(text);
        REQUIRE(trains.size() == 1);
        CHECK(trains[0].usable());
        CHECK_FALSE(trains[0].running);     // Car1Watch is missing
        CHECK(trains[0].distance.empty());
    }
}
