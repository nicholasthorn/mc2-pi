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

#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mc2::rules {

// The saved campaign's rules, or none when the file does not end as
// Mission::save leaves it. scratchPath is a file name to write the packet to
// (FitIniFile reads from a file); it is removed again.
inline std::optional<GameRules> savedCampaignRules(PacketFile& save, std::string_view scratchPath) {
    int end = save.getNumPackets() - 1;
    for (int type = STORAGE_TYPE_NUL; end >= 0; --end) {
        save.readPacketOffset(end, &type);
        if (type != STORAGE_TYPE_NUL)
            break;
    }
    char tag[4] = {};
    if (end < 2 || save.seekPacket(end) != NO_ERR || save.getPacketSize() != sizeof(tag))
        return std::nullopt;
    save.readPacket(end, reinterpret_cast<unsigned char*>(tag));
    const int logistics = end - 2;
    if (std::memcmp(tag, "END", sizeof(tag)) != 0 || save.seekPacket(logistics) != NO_ERR || save.getPacketSize() <= 0)
        return std::nullopt;
    std::vector<unsigned char> data(static_cast<size_t>(save.getPacketSize()));
    save.readPacket(logistics, data.data());

    const std::string scratchFile(scratchPath);
    std::optional<GameRules> rules;
    {
        File scratch;
        if (scratch.create(scratchFile.c_str()) != NO_ERR)
            return std::nullopt;
        scratch.write(data.data(), static_cast<unsigned long>(data.size()));
    }
    {
        FitIniFile fit;
        if (fit.open(scratchFile.c_str()) == NO_ERR)
            rules = loadRules(fit);
    }
    std::remove(scratchFile.c_str());
    return rules;
}

}  // namespace mc2::rules
