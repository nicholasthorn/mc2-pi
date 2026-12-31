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
	}
	out.writeBlock("Variant0");
	out.writeIdString("Chassis", s.chassis);
	out.close();

	FitIniFile in;
	REQUIRE(in.open(path) == NO_ERR);
	const std::string why = mc2::save::campaignSaveRefused(in, 7, [](std::string_view chassis) { return chassis == "bushwacker"; });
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
