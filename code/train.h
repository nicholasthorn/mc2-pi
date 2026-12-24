// code/train.h
//
// Trains (planning/future-features/TRAINS.md): the mission's trains. A train
// is a list of the mission's ground vehicles and a track; once a tick this
// works out how far along the track each car is, and GroundVehicle::update
// stands the car there instead of driving it. A mission with no [Trains]
// block has no trains and nothing here does anything.
#pragma once

#include "train_track.h"

class FitIniFile;
class GameObject;

namespace mc2::train {

// The mission's trains, from its file (Mission::init) or from a save
// (Mission::load), once its parts exist. Replaces whatever was loaded.
void load(FitIniFile& missionFile, bool fromSave);

// Into a save's mission settings; nothing when there are no trains.
void save(FitIniFile& saveFile);

// Mission::destroy.
void clear();

// One tick, before the objects update. seconds is the tick's length.
void update(float seconds);

// For GroundVehicle::update: false unless the object is a car of a train.
// speed is the car's, metres a second (0 for one held behind a wreck).
bool carPose(const GameObject* object, Pose& pose, float& speed);

// For scripts. A train number that names no train does nothing and reads 0.
void setSpeed(long train, float metresPerSecond);
float speed(long train);
long carsAlive(long train);

}  // namespace mc2::train
