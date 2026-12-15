// code/brain_library.h
//
// The ABL brain library this mission runs (code/brain_execution_policy.h):
// decided once, when its corebrain first loads, so every brain of the mission
// comes from one library; recorded in its in-mission saves, and set from the
// record when one loads. Defined in code/ablmc2.cpp; initABL forgets it.
#pragma once

#include "brain_execution_policy.h"

#include <string>

// This mission's library, deciding it from the AI rule and the install when
// it is not decided yet.
mc2::brainpolicy::Library ABL_MissionBrainLibrary();

// A loaded save's library, for the brains rebuilt from it.
void ABL_SetMissionBrainLibrary(mc2::brainpolicy::Library library);

// Why this install cannot run the library, empty when it can.
std::string ABL_BrainLibraryUnavailable(mc2::brainpolicy::Library library);
