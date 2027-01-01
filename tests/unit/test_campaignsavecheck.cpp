// tests/unit/test_campaignsavecheck.cpp
//
// What a campaign save needs of this install, asked before the campaign in
// play is cleared (code/campaignsavecheck.h).
#include "doctest.h"

#include "campaignsavecheck.h"

#include <inifile.h>

#include <cstdio>
#include <string>

namespace {

struct SaveText
{
	long version = 7;
	const char* campaign = "campaigncheck_scratch.fit";
	const char* chassis = "bushwacker";
	long variants = 1;
	bool general = true;
	long groups = 2;
	const char* mech = "my bushwacker";	// the design of the one mech owned
};

std::string refused(const SaveText& s)
{
	const char* path = "campaignsave_scratch.fit";
	const char* campaignPath = "campaigncheck_scratch.fit";
	FitIniFile campaign;
	REQUIRE(campaign.create(campaignPath) == NO_ERR);
	campaign.writeBlock("Campaign");
	campaign.writeIdLong("GroupCount", s.groups);
	campaign.close();

	FitIniFile out;
	REQUIRE(out.create(path) == NO_ERR);
	out.writeBlock("Version");
	out.writeIdLong("VersionNumber", s.version);
	if (s.general)
	{
		out.writeBlock("General");
		out.writeIdString("CampaignFile", s.campaign);
		out.writeIdLong("VariantCount", s.variants);
		out.writeIdLong("InventoryCount", 1);
	}
	out.writeBlock("Variant0");
	out.writeIdString("Chassis", s.chassis);
	out.writeIdString("VariantName", "My Bushwacker");
	out.writeBlock("Inventory0");
	out.writeIdString("Variant", s.mech);
	out.close();

	FitIniFile in;
	REQUIRE(in.open(path) == NO_ERR);
	const std::string why = mc2::save::campaignSaveRefused(in, 7, [](std::string_view chassis) { return chassis == "bushwacker"; },
		[](std::string_view variant) { return variant == "Atlas Prime"; });
	in.close();
	std::remove(path);
	std::remove(campaignPath);
	return why;
}

} // namespace

TEST_CASE("campaign save: one this install can load is not refused")
{
	CHECK(refused({}) == "");
	CHECK(refused({.variants = 9}) == "");	// a list cut short ends there, as in the load
	CHECK(refused({.mech = "Atlas Prime"}) == "");
}

TEST_CASE("campaign save: one whose mech the load would lose is refused, by name")
{
	CHECK(refused({.mech = "Mad Cat Mk IV Prime"}).find("Mad Cat Mk IV Prime") != std::string::npos);
	CHECK(refused({.variants = 0}).find("my bushwacker") != std::string::npos);	// the load reads no design
}

TEST_CASE("campaign save: what the load would give up on is refused first")
{
	CHECK(refused({.version = 6}).find("another version") != std::string::npos);
	CHECK(refused({.general = false}).find("damaged") != std::string::npos);
	CHECK(refused({.campaign = "campaigncheck_gone.fit"}).find("not installed") != std::string::npos);
	CHECK(refused({.campaign = ""}).find("not installed") != std::string::npos);
	CHECK(refused({.groups = 0}).find("damaged") != std::string::npos);
	CHECK(refused({.chassis = "omnimech"}).find("omnimech") != std::string::npos);
}
