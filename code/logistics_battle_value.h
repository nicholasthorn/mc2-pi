// code/logistics_battle_value.h
//
// The engine side of Battle Value (code/battle_value.h): a logistics
// variant's value, the profile read from data/defs/rules/battle_value.fit,
// and the mech bay's difficulty line. From the Vulkan remaster's file of the
// same name (c5bc87466); the maths is in code/battle_value_loadout.h.
#pragma once

#include <string>

class LogisticsVariant;

namespace mc2bv {
struct Profile;

// The shared profile, read once: a loose or mod data/defs/rules/battle_value.fit
// if there is one, else the built-in copy; nullptr when it does not parse
// (callers then show no estimate).
const Profile* loadedProfile();

// Battle Value of a variant from its loadout; 0 when there is no profile.
int variantValue(LogisticsVariant& variant);

// "ESTIMATED DIFFICULTY: <tier>" for the player's force group against the
// current stock campaign mission; empty when there is no estimate (another
// mission, no lance or no profile).
std::string lanceDifficultyLine();
}  // namespace mc2bv
