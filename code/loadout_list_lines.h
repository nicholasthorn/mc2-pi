// code/loadout_list_lines.h -- the electronics in a mech's loadout list.
//
// The list names every fitted component, then a sensor and an ECM the chassis
// has of its own. LogisticsVariant::getSensorID and getECM say what the chassis
// can carry, so a fitted one was named twice (remaster b05f7cdba).
#pragma once

namespace mc2::loadout_list {

// The component to name after the fitted ones, 0 for none.
constexpr long builtInLine(bool fitted, long chassisId)
{
	return (!fitted && (chassisId > 0)) ? chassisId : 0;
}

} // namespace mc2::loadout_list
