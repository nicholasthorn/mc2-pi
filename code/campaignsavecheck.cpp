// code/campaignsavecheck.cpp: see campaignsavecheck.h

#include "campaignsavecheck.h"

#include "movesavebounds.h"

#include <inifile.h>
#include <mc2format.h>

namespace mc2::save {

std::string campaignSaveRefused(FitIniFile& save, long version, const std::function<bool(std::string_view chassis)>& hasChassis)
{
	long saved = 0;
	if (save.seekBlock("Version") != NO_ERR || save.readIdLong("VersionNumber", saved) != NO_ERR || saved != version)
		return "It is from another version of the game.";

	char name[256] = {};
	if (save.seekBlock("General") != NO_ERR || save.readIdString("CampaignFile", name, sizeof(name) - 1) != NO_ERR)
		return "It is damaged.";
	long variants = 0;
	save.readIdLong("VariantCount", variants);

	FitIniFile campaign;
	if (name[0] == 0 || campaign.open(name) != NO_ERR)
		return mc2::fmt::format("Its campaign ({}) is not installed.", name);
	long groups = 0;
	if (campaign.seekBlock("Campaign") != NO_ERR || campaign.readIdLong("GroupCount", groups) != NO_ERR ||
		groups < 1 || !savedListCountValid(groups))
		return mc2::fmt::format("Its campaign ({}) is damaged.", name);

	// (a count out of range is cut, and a missing block ends the list, in the load)
	for (long i = 0; i < variants && i < MAX_SAVED_LIST_COUNT; ++i)
	{
		if (save.seekBlock(mc2::fmt::format("Variant{}", i).c_str()) != NO_ERR)
			break;
		char chassis[256] = {};
		save.readIdString("Chassis", chassis, sizeof(chassis) - 1);
		if (!hasChassis(chassis))
			return mc2::fmt::format("It has a mech this install does not have ({}).", chassis);
	}
	return {};
}

} // namespace mc2::save
