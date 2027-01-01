// code/mover_sim_rules.h: pure rules for how a mover moves, unit tested.
#pragma once

#include <algorithm>

namespace mc2::mover_sim {

// One frame's turn of a pivot: what is wanted, at most maxRate (0 or more) to
// either side.
inline float clampPivotTurn (float wanted, float maxRate) {
	return std::clamp(wanted, -maxRate, maxRate);
}

} // namespace mc2::mover_sim
