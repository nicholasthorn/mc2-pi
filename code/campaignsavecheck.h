// code/campaignsavecheck.h -- can this install load a campaign save?
//
// Asked before LogisticsData::load, which clears the campaign in play before
// it reads the new one: a save it then gave up on left the player with
// neither (the Vulkan remaster's 139cb1843 has the same rule).
#pragma once

#include <functional>
#include <string>
#include <string_view>

class FitIniFile;

namespace mc2::save {

// Why the save cannot be loaded, in words for the player; empty when it can.
// hasVariant answers for the designs the game itself has: the save's own are
// read from it. The load drops a mech whose design is neither, and the next
// save would make that permanent (the remaster's fcfd23a751).
std::string campaignSaveRefused(FitIniFile& save, long version, const std::function<bool(std::string_view chassis)>& hasChassis,
	const std::function<bool(std::string_view variant)>& hasVariant);

} // namespace mc2::save
