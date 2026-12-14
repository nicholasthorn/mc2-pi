// code/game_rules_save.h
//
// The rules an in-mission save's campaign plays under, read before the rest
// of the save. Mission::load builds the ABL brains long before it reaches the
// save's logistics data, and the AI rule (code/brain_execution_policy.h)
// decides which brain files those are.
//
// Mission::save writes the logistics data (a FIT file, with the [GameRules]
// block of code/game_rules_fit.h) as the third packet from the end: then the
// current mission number and a closing "END". The packet file reserves more
// slots than it fills, so the end is the last slot that is not empty.
#pragma once

#include "game_rules_fit.h"
#include "packet.h"

#include <cstring>
#include <optional>
#include <vector>

namespace mc2::rules {

// The saved campaign's rules, or none when the file does not end as
// Mission::save leaves it.
inline std::optional<GameRules> savedCampaignRules(PacketFile& save) {
    int end = save.getNumPackets() - 1;
    int type = STORAGE_TYPE_NUL;
    for (; end >= 0; --end) {
        save.readPacketOffset(end, &type);
        if (type != STORAGE_TYPE_NUL)
            break;
    }
    // the size first: readPacket copies the whole packet
    char tag[4] = {};
    if (end < 2 || save.seekPacket(end) != NO_ERR || save.getPacketSize() != sizeof(tag) ||
        save.readPacket(end, reinterpret_cast<unsigned char*>(tag)) != sizeof(tag) ||
        std::memcmp(tag, "END", sizeof(tag)) != 0)
        return std::nullopt;
    const int logistics = end - 2;
    if (save.seekPacket(logistics) != NO_ERR || save.getPacketSize() <= 0)
        return std::nullopt;
    std::vector<char> data(static_cast<size_t>(save.getPacketSize()));
    save.readPacket(logistics, reinterpret_cast<unsigned char*>(data.data()));

    // FitIniFile reads a FIT held in memory through a parent File
    File memory;
    if (memory.open(data.data(), static_cast<int>(data.size())) != NO_ERR)
        return std::nullopt;
    FitIniFile fit;
    if (fit.open(&memory, static_cast<unsigned long>(data.size())) != NO_ERR)
        return std::nullopt;
    return loadRules(fit);
}

}  // namespace mc2::rules
