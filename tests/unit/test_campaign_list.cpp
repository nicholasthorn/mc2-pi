// The campaign list's and the game picker's logic (code/campaign_list.h,
// code/game_picker.h)
#include "doctest.h"

#include "campaign_list.h"
#include "game_picker.h"

#include <string>

using namespace mc2::campaigns;
using mc2::game_picker::Choice;
using mc2::game_picker::Outcome;
using mc2::game_picker::outcome;

TEST_SUITE_BEGIN("CampaignList");

TEST_CASE("an archive's campaigns") {
    CHECK(nameInArchive("data/campaign/reap3_campaign.fit", "data/campaign/") == "reap3_campaign");
    CHECK(nameInArchive("data/campaign/old/reap3.fit", "data/campaign/").empty());
    CHECK(nameInArchive("data/campaign/reap3.tga", "data/campaign/").empty());
    CHECK(nameInArchive("data/campaign/.fit", "data/campaign/").empty());
    CHECK(nameInArchive("data/missions/mc2_01.fit", "data/campaign/").empty());
    CHECK(nameInArchive("", "data/campaign/").empty());
}

TEST_CASE("a campaign's name is one name, not a path") {
    CHECK(validName("campaign"));
    CHECK(validName("Clan Wars 2"));
    CHECK_FALSE(validName(""));
    CHECK_FALSE(validName("../savegame/x"));
    CHECK_FALSE(validName("a/b"));
    CHECK_FALSE(validName("a\\b"));
    CHECK_FALSE(validName("c:x"));
    CHECK_FALSE(validName(".."));
    CHECK_FALSE(validName(std::string(200, 'a')));
}

TEST_CASE("each campaign is listed once, case ignored") {
    Listed listed;
    CHECK(listed.add("Campaign"));
    CHECK_FALSE(listed.add("campaign"));
    CHECK(listed.add("tutorial"));
    CHECK_FALSE(listed.add("a/b"));
}

TEST_CASE("a campaign file's title") {
    CHECK(titleIn("FITini\r\n\r\n[Campaign]\r\nst CampaignName = \"Clan Wars\"\r\nl GroupCount = 2\r\n[Group0]\r\n").text == "Clan Wars");
    const Title stock = titleIn("FITini\n[Campaign]\nl NameID = 60021\nl GroupCount=24\n");
    CHECK(stock.stringId == 60021);
    CHECK(stock.text.empty());
    // another block's keys are not the campaign's
    CHECK(titleIn("[Group0]\nst CampaignName = \"No\"\n[Campaign]\nl GroupCount = 1\n[Group1]\nst CampaignName = \"No\"\n").text.empty());
    CHECK(titleIn("[Campaign]\nst CampaignName = \"cut off").text == "cut off");
    CHECK(titleIn("[Campaign]\n// st CampaignName = \"Old\"\nst\tCampaignName=\"New\" // note\n").text == "New");
    // the game reads keys in any case
    CHECK(titleIn("[CAMPAIGN]\nst campaignname = \"Low\"\n").text == "Low");
    CHECK(titleIn("[campaign]\nl NAMEID = 7\n").stringId == 7);
    CHECK(titleIn("").text.empty());
    CHECK(titleIn("[Campaign").text.empty());
    CHECK(titleIn("[Campaign]\nl NameID =").stringId == 0);
}

TEST_CASE("what PLAY does") {
    CHECK(outcome(Choice{"", ""}, "", false) == Outcome::Close);
    CHECK(outcome(Choice{"", "tutorial"}, "", false) == Outcome::Start);
    CHECK(outcome(Choice{"omnitech", ""}, "", false) == Outcome::Restart);
    CHECK(outcome(Choice{"omnitech", "campaign"}, "", false) == Outcome::Restart);
    CHECK(outcome(Choice{"", ""}, "omnitech", false) == Outcome::Restart);
    // -mod holds the game, not its campaigns
    CHECK(outcome(Choice{"", ""}, "omnitech", true) == Outcome::Refuse);
    CHECK(outcome(Choice{"omnitech", "clanwars"}, "omnitech", true) == Outcome::Start);
}

TEST_SUITE_END();
