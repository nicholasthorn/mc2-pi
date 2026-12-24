// code/train_fit.h
//
// Trains (planning/future-features/TRAINS.md) as a mission file gives them
// and as an in-mission save keeps them: the same blocks, the save adding where
// each car has got to.
//
//   [Trains]
//   l NumTrains = 1
//
//   [Train0]
//   l NumCars = 3            the cars are mission parts, the engine first
//   l Car0 = 12
//   l Car1 = 13
//   l Car2 = 14
//   f Spacing = 60.0         between cars, world units
//   f Speed = 0.0            metres a second at the start; setTrainSpeed changes it
//   f Acceleration = 2.0     metres a second squared; 0 or absent: at once
//   f Start = 120.0          optional: the engine's distance along the track
//   f RamDamage = 190.0      optional: what a unit takes when the train rams
//                            it; 0 or absent: the train passes through units
//   l NumPoints = 2          the track, world units
//   f Point0X = -1000.0
//   f Point0Y = 500.0
//   f Point1X = 1000.0
//   f Point1Y = 500.0
//
// A save adds "b Running", "f SpeedNow" and, for each car, "f Car<i>Distance"
// and "l Car<i>Watch" (its object's watch id: a loaded save has its objects
// back under those, but not the mission's part numbers).
//
// A train the reader cannot use keeps its number, so the trains after it are
// still the ones the mission script means, and is left empty.
#pragma once

#include "inifile.h"
#include "train_track.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace mc2::train {

inline constexpr long kMaxTrains = 16;
inline constexpr long kMaxCars = 32;
inline constexpr long kMaxPoints = 1024;

struct TrainSpec {
    std::vector<long> parts;    // mission part numbers, the engine first
    std::vector<Point> points;  // the track
    float spacing = 0.0f;       // world units
    float speed = 0.0f;         // the speed asked for, metres a second
    float acceleration = 0.0f;  // metres a second squared
    float start = -1.0f;        // negative: where the engine's part stands
    float ramDamage = 0.0f;     // 0: the train passes through units

    // only in a save
    bool running = false;         // the three below were read
    float speedNow = 0.0f;        // metres a second
    std::vector<float> distance;  // of each car along the track, world units
    std::vector<long> watch;      // each car's object, by watch id

    bool usable() const { return !parts.empty() && points.size() >= 2 && spacing > 0.0f; }
};

namespace detail {

inline float finiteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

inline TrainSpec readTrain(FitIniFile& fit) {
    TrainSpec spec;
    char key[32];
    long cars = 0;
    long points = 0;
    if (fit.readIdLong("NumCars", cars) != NO_ERR || cars < 1 || cars > kMaxCars ||
        fit.readIdLong("NumPoints", points) != NO_ERR || points < 2 || points > kMaxPoints)
        return {};

    for (long i = 0; i < cars; ++i) {
        long part = 0;
        std::snprintf(key, sizeof(key), "Car%ld", i);
        if (fit.readIdLong(key, part) != NO_ERR || part < 1)
            return {};
        spec.parts.push_back(part);
    }
    for (long i = 0; i < points; ++i) {
        Point p;
        std::snprintf(key, sizeof(key), "Point%ldX", i);
        const long gotX = fit.readIdFloat(key, p.x);
        std::snprintf(key, sizeof(key), "Point%ldY", i);
        if (gotX != NO_ERR || fit.readIdFloat(key, p.y) != NO_ERR || !std::isfinite(p.x) || !std::isfinite(p.y))
            return {};
        spec.points.push_back(p);
    }

    fit.readIdFloat("Spacing", spec.spacing);
    spec.spacing = finiteOr(spec.spacing, 0.0f);
    fit.readIdFloat("Speed", spec.speed);
    spec.speed = finiteOr(spec.speed, 0.0f);
    fit.readIdFloat("Acceleration", spec.acceleration);
    spec.acceleration = std::fmax(finiteOr(spec.acceleration, 0.0f), 0.0f);
    if (fit.readIdFloat("Start", spec.start) != NO_ERR || !std::isfinite(spec.start))
        spec.start = -1.0f;
    fit.readIdFloat("RamDamage", spec.ramDamage);
    spec.ramDamage = std::fmin(std::fmax(finiteOr(spec.ramDamage, 0.0f), 0.0f), kMaxRamDamage);

    bool running = false;
    if (fit.readIdBoolean("Running", running) == NO_ERR && running) {
        std::vector<float> distance;
        std::vector<long> watch;
        float speedNow = 0.0f;
        bool whole = fit.readIdFloat("SpeedNow", speedNow) == NO_ERR && std::isfinite(speedNow);
        for (long i = 0; whole && i < cars; ++i) {
            float d = 0.0f;
            std::snprintf(key, sizeof(key), "Car%ldDistance", i);
            whole = fit.readIdFloat(key, d) == NO_ERR && std::isfinite(d);
            distance.push_back(d);
            long id = 0;
            std::snprintf(key, sizeof(key), "Car%ldWatch", i);
            whole = whole && fit.readIdLong(key, id) == NO_ERR && id > 0;
            watch.push_back(id);
        }
        // half a state is none: the train starts again from the mission's
        if (whole) {
            spec.running = true;
            spec.speedNow = speedNow;
            spec.distance = distance;
            spec.watch = watch;
        }
    }
    return spec.usable() ? spec : TrainSpec{};
}

}  // namespace detail

// The trains of a mission file or a save: none when it has no [Trains].
inline std::vector<TrainSpec> readTrains(FitIniFile& fit) {
    std::vector<TrainSpec> trains;
    long count = 0;
    if (fit.seekBlock("Trains") != NO_ERR || fit.readIdLong("NumTrains", count) != NO_ERR || count < 1)
        return trains;
    if (count > kMaxTrains)
        count = kMaxTrains;
    for (long i = 0; i < count; ++i) {
        char block[32];
        std::snprintf(block, sizeof(block), "Train%ld", i);
        trains.push_back(fit.seekBlock(block) == NO_ERR ? detail::readTrain(fit) : TrainSpec{});
    }
    return trains;
}

// Writes what readTrains reads; nothing for no trains, so a mission without
// one saves as it always has.
inline void writeTrains(FitIniFile& fit, const std::vector<TrainSpec>& trains) {
    if (trains.empty())
        return;
    char key[32];
    fit.writeBlock("Trains");
    fit.writeIdLong("NumTrains", static_cast<long>(trains.size()));
    for (std::size_t t = 0; t < trains.size(); ++t) {
        const TrainSpec& spec = trains[t];
        std::snprintf(key, sizeof(key), "Train%zu", t);
        fit.writeBlock(key);
        fit.writeIdLong("NumCars", static_cast<long>(spec.parts.size()));
        for (std::size_t i = 0; i < spec.parts.size(); ++i) {
            std::snprintf(key, sizeof(key), "Car%zu", i);
            fit.writeIdLong(key, spec.parts[i]);
        }
        fit.writeIdFloat("Spacing", spec.spacing);
        fit.writeIdFloat("Speed", spec.speed);
        fit.writeIdFloat("Acceleration", spec.acceleration);
        fit.writeIdFloat("Start", spec.start);
        if (spec.ramDamage > 0.0f)
            fit.writeIdFloat("RamDamage", spec.ramDamage);
        fit.writeIdLong("NumPoints", static_cast<long>(spec.points.size()));
        for (std::size_t i = 0; i < spec.points.size(); ++i) {
            std::snprintf(key, sizeof(key), "Point%zuX", i);
            fit.writeIdFloat(key, spec.points[i].x);
            std::snprintf(key, sizeof(key), "Point%zuY", i);
            fit.writeIdFloat(key, spec.points[i].y);
        }
        if (spec.running && spec.distance.size() == spec.parts.size() && spec.watch.size() == spec.parts.size()) {
            fit.writeIdBoolean("Running", true);
            fit.writeIdFloat("SpeedNow", spec.speedNow);
            for (std::size_t i = 0; i < spec.distance.size(); ++i) {
                std::snprintf(key, sizeof(key), "Car%zuDistance", i);
                fit.writeIdFloat(key, spec.distance[i]);
                std::snprintf(key, sizeof(key), "Car%zuWatch", i);
                fit.writeIdLong(key, spec.watch[i]);
            }
        }
    }
}

}  // namespace mc2::train
