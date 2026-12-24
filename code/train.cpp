// code/train.cpp: see train.h

#include "train.h"

#include "train_fit.h"

#include <mclib.h>
#include <mission.h>
#include <objmgr.h>
#include <gvehicl.h>
#include <multplyr.h>
#include "utils/mc2log.h"

#include <cmath>
#include <cstddef>
#include <vector>

namespace mc2::train {

namespace {

struct Train {
    TrainSpec spec;                // as the mission gave it; empty when unusable
    Track track;
    std::vector<unsigned long> watch;  // each car's object
    std::vector<float> distance;       // each car's place along the track, world units
    float speedNow = 0.0f;             // metres a second
    float wanted = 0.0f;               // metres a second
    int pulled = 0;                    // cars the engine pulled last tick

    bool usable() const { return !watch.empty(); }
};

std::vector<Train> g_trains;

GroundVehicle* carObject(unsigned long watchId) {
    GameObject* object = ObjectManager ? ObjectManager->getByWatchID(watchId) : nullptr;
    if (!object || object->getObjectClass() != GROUNDVEHICLE)
        return nullptr;
    return static_cast<GroundVehicle*>(object);
}

bool carAlive(unsigned long watchId) {
    GroundVehicle* car = carObject(watchId);
    return car && car->getExists() && !car->isDestroyed() && !car->isDisabled();
}

std::vector<bool> aliveCars(const Train& train) {
    std::vector<bool> alive;
    for (unsigned long id : train.watch)
        alive.push_back(carAlive(id));
    return alive;
}

bool isCar(unsigned long watchId) {
    for (const Train& train : g_trains)
        for (unsigned long id : train.watch)
            if (id == watchId)
                return true;
    return false;
}

// One blow: the damage in parts, each where the engine's own collision rule
// puts it, so a heavy blow goes over the whole unit as a salvo does and is
// not spent on one arm.
void strike(GameObject* target, GameObject* from, float damage) {
    const float kPart = 20.0f;
    // a unit put out of action takes no more: the rest would only strip a
    // wreck of its salvage
    while (damage > 0.0f && target->getExists() && !target->isDestroyed() && !target->isDisabled()) {
        const float part = std::fmin(damage, kPart);
        damage -= part;
        WeaponShotInfo shot;
        // no attacker: the mission's number is the damage, whatever the difficulty
        shot.init(0, -1, part, target->calcHitLocation(from, -1, ATTACKSOURCE_COLLISION, 0),
                  target->relFacingTo(from->getPosition()));
        target->handleWeaponHit(&shot, false);
    }
}

// The first unit a pulled car of this moving train runs into, if the train
// rams (TrainSpec::ramDamage): the unit is pushed to the next open cell and
// takes the train's ram damage, the car takes half the unit's tons, and the
// train stops dead. It picks up speed again by itself. Wrecks, other cars and
// units under 20 tons are passed through, as every unit is when the train
// does not ram.
void ram(Train& train, std::size_t number) {
    if (!ObjectManager || !rams(train.spec.ramDamage, train.speedNow, kRamMinTons))
        return;
    for (int i = 0; i < train.pulled; ++i) {
        GroundVehicle* car = carObject(train.watch[static_cast<std::size_t>(i)]);
        if (!car)
            continue;
        const Pose pose = train.track.poseAt(train.distance[static_cast<std::size_t>(i)]);
        const float carRadius = car->getExtentRadius();
        for (long m = 0; m < ObjectManager->getNumMovers(); ++m) {
            Mover* unit = ObjectManager->getMover(m);
            if (!unit || !unit->getExists() || unit->isDestroyed() || unit->isDisabled() || !unit->getPilot())
                continue;
            // nothing in the air is on the track
            if (unit->getMoveType() == MOVETYPE_AIR || unit->isJumping())
                continue;
            const long kind = unit->getObjectClass();
            if ((kind != BATTLEMECH && kind != GROUNDVEHICLE) || isCar(unit->getWatchID(false)))
                continue;
            const float tons = unit->getTonnage();
            const glm::vec3 at = unit->getPosition();
            if (!rams(train.spec.ramDamage, train.speedNow, tons) ||
                !touching(pose.at, carRadius, {at.x, at.y}, unit->getExtentRadius()))
                continue;
            MC2_EVENT_NOVER_OUT(Smoke, "TRAIN", "{} car {} rammed a unit of {:.0f} tons: {:.0f} damage", number, i,
                                static_cast<double>(tons), static_cast<double>(train.spec.ramDamage));
            unit->bounceToAdjCell();
            strike(unit, car, train.spec.ramDamage);
            strike(car, unit, tons * 0.5f);
            train.speedNow = 0.0f;
            return;
        }
    }
}

Train* find(long number) {
    if (number < 0 || static_cast<std::size_t>(number) >= g_trains.size())
        return nullptr;
    Train& train = g_trains[static_cast<std::size_t>(number)];
    return train.usable() ? &train : nullptr;
}

// The spec's cars as objects: every one a ground vehicle of this mission, and
// none already in a train. A save names them by watch id: Mission::load brings
// the objects back under those, and does not read the parts' own.
bool resolveCars(Train& train, long number, bool saved) {
    for (std::size_t i = 0; i < train.spec.parts.size(); ++i) {
        const long part = train.spec.parts[i];
        GameObject* object = nullptr;
        if (saved)
            object = ObjectManager ? ObjectManager->getByWatchID(static_cast<unsigned long>(train.spec.watch[i])) : nullptr;
        else if (mission)
            object = mission->getPartObject(part);
        if (!object || object->getObjectClass() != GROUNDVEHICLE) {
            PAUSE(("Train %ld: part %ld is not a ground vehicle of this mission. Train left out", number, part));
            return false;
        }
        const unsigned long id = object->getWatchID();
        for (const Train& other : g_trains)
            for (unsigned long taken : other.watch)
                if (taken == id) {
                    PAUSE(("Train %ld: part %ld is already a car of a train. Train left out", number, part));
                    return false;
                }
        for (unsigned long taken : train.watch)
            if (taken == id) {
                PAUSE(("Train %ld: part %ld is listed twice. Train left out", number, part));
                return false;
            }
        train.watch.push_back(id);
    }
    return true;
}

// Where the cars stand when the mission starts, and the cars put there.
void placeAtStart(Train& train) {
    Consist consist;
    consist.cars = static_cast<int>(train.watch.size());
    consist.spacing = train.spec.spacing;
    float head = train.spec.start;
    if (head < 0.0f) {
        const glm::vec3 at = carObject(train.watch[0])->getPosition();
        head = train.track.nearestDistance({at.x, at.y});
    }
    // the last car on the line, and the engine too
    head = std::fmin(std::fmax(head, startHead(consist)), train.track.length());
    Motion motion;
    motion.head = head;
    for (std::size_t i = 0; i < train.watch.size(); ++i) {
        train.distance.push_back(carDistance(motion, static_cast<int>(i), consist.spacing));
        const Pose pose = train.track.poseAt(train.distance[i]);
        GroundVehicle* car = carObject(train.watch[i]);
        glm::vec3 position(pose.at.x, pose.at.y, 0.0f);
        position.z = land ? land->getTerrainElevation(position) : 0.0f;
        car->setPosition(position);
        car->setRotation(pose.rotation);
    }
}

}  // namespace

void clear() {
    g_trains.clear();
}

void load(FitIniFile& missionFile, bool fromSave) {
    clear();
    const std::vector<TrainSpec> specs = readTrains(missionFile);
    if (specs.empty())
        return;
    if (MPlayer) {
        // nothing sends a train's place to the other players
        PAUSE(("Trains are not supported in a network game: %d left out", static_cast<int>(specs.size())));
        return;
    }
    for (std::size_t n = 0; n < specs.size(); ++n) {
        const long number = static_cast<long>(n);
        g_trains.emplace_back();
        // (resolveCars looks through g_trains, this one included)
        Train train;
        train.spec = specs[n];
        if (!train.spec.usable()) {
            PAUSE(("Train %ld: block missing or not usable (cars, track points, spacing). Train left out", number));
            continue;
        }
        train.track = Track(train.spec.points);
        if (!train.track.usable()) {
            PAUSE(("Train %ld: its track has no length. Train left out", number));
            continue;
        }
        const bool saved = fromSave && train.spec.running;
        Consist whole;
        whole.cars = static_cast<int>(train.spec.parts.size());
        whole.spacing = train.spec.spacing;
        if (tailLength(whole) > train.track.length()) {
            PAUSE(("Train %ld: its cars take more room than its track has. Train left out", number));
            continue;
        }
        if (!resolveCars(train, number, saved))
            continue;
        train.wanted = train.spec.speed;
        if (saved) {
            train.distance = train.spec.distance;
            train.speedNow = train.spec.speedNow;
        } else {
            placeAtStart(train);
        }
        train.pulled = static_cast<int>(train.watch.size());
        MC2_EVENT_NOVER_OUT(Smoke, "TRAIN", "{} {}: {} cars, track {:.1f}, engine at {:.1f}", number,
                            fromSave ? "restored" : "loaded", train.watch.size(),
                            static_cast<double>(train.track.length()), static_cast<double>(train.distance[0]));
        g_trains.back() = std::move(train);
    }
}

void save(FitIniFile& saveFile) {
    std::vector<TrainSpec> specs;
    for (const Train& train : g_trains) {
        TrainSpec spec = train.spec;
        if (train.usable()) {
            spec.speed = train.wanted;
            spec.running = true;
            spec.speedNow = train.speedNow;
            spec.distance = train.distance;
            spec.watch.assign(train.watch.begin(), train.watch.end());
        } else {
            spec = TrainSpec{};  // still left out when loaded, and still counted
        }
        specs.push_back(spec);
    }
    writeTrains(saveFile, specs);
}

void update(float seconds) {
    for (std::size_t n = 0; n < g_trains.size(); ++n) {
        Train& train = g_trains[n];
        if (!train.usable())
            continue;
        const int pulled = pulledCars(aliveCars(train));
        if (pulled != train.pulled) {
            MC2_EVENT_NOVER_OUT(Smoke, "TRAIN", "{} pulls {} of {} cars", n, pulled, train.watch.size());
            train.pulled = pulled;
        }
        if (pulled == 0) {
            train.speedNow = 0.0f;
            continue;
        }
        Consist consist;
        consist.cars = pulled;
        consist.spacing = train.spec.spacing;
        consist.acceleration = runningAcceleration(train.spec.acceleration, train.spec.ramDamage) * worldUnitsPerMeter;
        // a wreck behind the pulled cars is in the way of backing up
        if (static_cast<std::size_t>(pulled) < train.distance.size())
            consist.tailStop = train.distance[static_cast<std::size_t>(pulled)] + train.spec.spacing;
        Motion motion;
        motion.head = train.distance[0];
        motion.speed = train.speedNow * worldUnitsPerMeter;
        motion.targetSpeed = train.wanted * worldUnitsPerMeter;
        const bool wasMoving = motion.speed != 0.0f;
        advance(motion, train.track, consist, seconds);
        train.speedNow = motion.speed / worldUnitsPerMeter;
        for (int i = 0; i < pulled; ++i)
            train.distance[static_cast<std::size_t>(i)] = carDistance(motion, i, consist.spacing);
        ram(train, n);

        // once: a train held at the end has no speed the tick after
        if (wasMoving && motion.speed == 0.0f && atEnd(motion, train.track, consist))
            MC2_EVENT_NOVER_OUT(Smoke, "TRAIN", "{} stopped at the end of the line, engine at {:.1f} of {:.1f}", n,
                                static_cast<double>(motion.head), static_cast<double>(train.track.length()));
    }
}

bool carPose(const GameObject* object, Pose& pose, float& speed) {
    if (g_trains.empty() || !object)
        return false;
    const unsigned long id = const_cast<GameObject*>(object)->getWatchID(false);
    if (!id)
        return false;
    for (const Train& train : g_trains)
        for (std::size_t i = 0; i < train.watch.size(); ++i)
            if (train.watch[i] == id) {
                pose = train.track.poseAt(train.distance[i]);
                speed = static_cast<int>(i) < train.pulled ? train.speedNow : 0.0f;
                return true;
            }
    return false;
}

void setSpeed(long number, float metresPerSecond) {
    Train* train = find(number);
    if (!train || !std::isfinite(metresPerSecond))
        return;
    if (train->wanted != metresPerSecond)
        MC2_EVENT_NOVER_OUT(Smoke, "TRAIN", "{} speed set to {:.1f}", number, static_cast<double>(metresPerSecond));
    train->wanted = metresPerSecond;
}

float speed(long number) {
    const Train* train = find(number);
    return train ? train->speedNow : 0.0f;
}

long carsAlive(long number) {
    const Train* train = find(number);
    long alive = 0;
    if (train)
        for (unsigned long id : train->watch)
            alive += carAlive(id) ? 1 : 0;
    return alive;
}

}  // namespace mc2::train
