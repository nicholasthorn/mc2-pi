// code/mover_health.h: pure rules for a mover's battle rating, unit tested.
#pragma once

namespace mover_health {

// The part of a location's armor that is left. A location that has none to
// lose (a mod's sheet may say 0) counts as whole, not as 0/0.
inline float armorRatio (float current, float maximum) {
	return (maximum > 0.0f) ? (current / maximum) : 1.0f;
}

constexpr long MAX_WOUND_INDEX = 6;		// the last entry of a pilotWoundTable

// A pilot's wounds as an index of the 7 entries of a pilotWoundTable.
inline long woundIndex (float wounds) {
	if (!(wounds > 0.0f))
		return 0;
	return (wounds >= static_cast<float>(MAX_WOUND_INDEX)) ? MAX_WOUND_INDEX : static_cast<long>(wounds);
}

} // namespace mover_health
