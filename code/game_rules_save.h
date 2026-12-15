// code/game_rules_save.h
//
// The rules an in-mission save's campaign plays under, and the ABL brain
// library its mission ran (code/brain_execution_policy.h), read before the
// rest of the save. Mission::load builds the brains long before it reaches the
// save's logistics data, and they must be built from the library they were
// saved with. Mission::save adds that library after the logistics data, in a
// [MissionBrains] block; a save from before the record has none. It rides in
// that packet, not a new one, so the save's packets stay where older builds
// look for them (the mission number and "END" after it).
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
#include <string>
#include <string_view>
#include <vector>

namespace mc2::rules {

struct SavedCampaign {
    GameRules rules;
    std::string brainLibrary;  // a mc2::brainpolicy::libraryName; empty when not recorded
};

inline constexpr const char* kBrainBlock = "MissionBrains";
inline constexpr const char* kBrainLibraryKey = "Library";
inline constexpr const char* kUnreadableLibrary = "(unreadable)";

// Mission::save's record of the brain library, after the logistics data.
inline void saveBrainLibrary(FitIniFile& fit, std::string_view library) {
    fit.writeBlock(kBrainBlock);
    fit.writeIdString(kBrainLibraryKey, std::string(library).c_str());
}

// The saved campaign's rules and brain library, or none when the file does
// not end as Mission::save leaves it.
inline std::optional<SavedCampaign> savedCampaign(PacketFile& save) {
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
    SavedCampaign saved{loadRules(fit), {}};
    // a record that cannot be read names no library, and is refused as one
    // this build does not have
    char library[64] = {};
    if (fit.seekBlock(kBrainBlock) == NO_ERR)
        saved.brainLibrary = fit.readIdString(kBrainLibraryKey, library, sizeof(library)) == NO_ERR && library[0]
            ? library : kUnreadableLibrary;
    return saved;
}

}  // namespace mc2::rules
