// tests/unit/test_game_rules_save.cpp
//
// Reading an in-mission save's campaign rules before the rest of it
// (code/game_rules_save.h). The saves here are laid out as Mission::save
// writes one: slots reserved, a run of packets, the logistics FIT third
// from the end, then the mission number and "END".
#include "doctest.h"

#include "game_rules_save.h"

#include <cstdio>
#include <string>
#include <vector>

using mc2::rules::GameRules;

namespace {

std::vector<unsigned char> logisticsFit(const GameRules& rules) {
    const char* path = "game_rules_save_fit_scratch.fit";
    {
        FitIniFile out;
        REQUIRE(out.create(path) == NO_ERR);
        out.writeBlock("General");
        out.writeIdLong("PilotCount", 0);
        mc2::rules::saveRules(out, rules);
        out.writeBlock("Pilot0");
        out.writeIdString("FileName", "pmw00031");
        out.close();
    }
    std::vector<unsigned char> bytes;
    if (FILE* f = std::fopen(path, "rb")) {
        for (int c; (c = std::fgetc(f)) != EOF;) bytes.push_back(static_cast<unsigned char>(c));
        std::fclose(f);
    }
    std::remove(path);
    return bytes;
}

// The save: version, campaign name, a mover packet, logistics, mission number, END.
void writeSave(const char* path, const std::vector<unsigned char>& logistics, bool withEnd = true) {
    PacketFile save;
    REQUIRE(save.create(path) == NO_ERR);
    save.reserve(64);
    int packet = 0;
    char version[] = "Version 1";
    char name[] = "campaign";
    unsigned char movers[300] = {1, 2, 3};
    long missionNum = 4;
    save.writePacket(packet++, reinterpret_cast<MemoryPtr>(version), sizeof(version), STORAGE_TYPE_RAW);
    save.writePacket(packet++, reinterpret_cast<MemoryPtr>(name), sizeof(name), STORAGE_TYPE_RAW);
    save.writePacket(packet++, movers, sizeof(movers), STORAGE_TYPE_ZLIB);
    save.writePacket(packet++, const_cast<MemoryPtr>(logistics.data()), static_cast<unsigned int>(logistics.size()), STORAGE_TYPE_ZLIB);
    save.writePacket(packet++, reinterpret_cast<MemoryPtr>(&missionNum), 4, STORAGE_TYPE_RAW);
    if (withEnd)
        save.writePacket(packet++, reinterpret_cast<MemoryPtr>(const_cast<char*>("END")), 4, STORAGE_TYPE_RAW);
    save.close();
}

std::optional<GameRules> readBack(const char* path) {
    PacketFile in;
    REQUIRE(in.open(path) == NO_ERR);
    auto rules = mc2::rules::savedCampaignRules(in, "game_rules_save_read_scratch.fit");
    in.close();
    std::remove(path);
    return rules;
}

}  // namespace

TEST_CASE("game rules: an in-mission save's campaign rules read before the rest of it") {
    GameRules magic;
    magic.ai = 1;
    magic.cbillMultiplier = 150;
    writeSave("game_rules_save_magic.ims", logisticsFit(magic));
    const auto rules = readBack("game_rules_save_magic.ims");
    REQUIRE(rules.has_value());
    CHECK(*rules == magic);

    // a stock campaign writes no block, and reads back stock
    writeSave("game_rules_save_stock.ims", logisticsFit(GameRules{}));
    const auto stock = readBack("game_rules_save_stock.ims");
    REQUIRE(stock.has_value());
    CHECK(*stock == GameRules{});
}

TEST_CASE("game rules: a save that does not end as Mission::save leaves it gives no rules") {
    writeSave("game_rules_save_noend.ims", logisticsFit(GameRules{}), false);
    CHECK_FALSE(readBack("game_rules_save_noend.ims").has_value());

    {
        PacketFile empty;
        REQUIRE(empty.create("game_rules_save_empty.ims") == NO_ERR);
        empty.reserve(8);
        empty.close();
    }
    CHECK_FALSE(readBack("game_rules_save_empty.ims").has_value());
}
