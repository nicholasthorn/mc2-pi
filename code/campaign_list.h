// code/campaign_list.h
//
// The pure part of listing a game's campaigns (code/campaigncatalog.cpp does
// the reading): which names count, each once, and the title in a campaign
// file. Also the campaign a restart is to start (StartOnBoot in options.cfg,
// planning/future-features/OPTIONS-AND-PICKER.md).
#pragma once

#include "utils/mod_layers.h"

#include <charconv>
#include <set>
#include <string>
#include <string_view>

namespace mc2::campaigns {

struct Campaign {
    std::string file;       // in data/campaign/, without .fit
    std::string title;
};

// A name as the list compares them: case ignored.
inline std::string lowerName(std::string_view name) { return mod_layers::lower(std::string(name)); }

// A campaign file's name that is safe to put in a path: one name, no folder.
// options.cfg and the mods are files anyone can edit.
constexpr std::string_view::size_type kMaxName = 124;
inline bool validName(std::string_view name) {
    return !name.empty() && name.size() < kMaxName && name[0] != '.' && name.find_first_of("/\\:*?\"<>|\n\r") == std::string_view::npos;
}

// The campaign an archive's entry is, "" for any other file:
// "data/campaign/reap3.fit" is "reap3". folder ends in '/'; both are lower case
// with '/', as FastFile::open makes its entries.
inline std::string nameInArchive(std::string_view entry, std::string_view folder) {
    if (!entry.starts_with(folder)) return {};
    const std::string name = mod_layers::stemWithExtension(entry.substr(folder.size()), ".fit");
    return validName(name) ? name : std::string();
}

// The names listed so far: each is listed once, the first time it is found.
class Listed {
public:
    bool add(std::string_view name) { return validName(name) && names.insert(lowerName(name)).second; }

private:
    std::set<std::string> names;
};

// What a campaign file calls itself: text, or a number in the game's string
// table (stock's two). Both empty when it does not say.
struct Title {
    std::string text;
    long stringId = 0;
};
inline Title titleIn(std::string_view fit) {
    const auto trim = [](std::string_view s) {
        const auto first = s.find_first_not_of(" \t\r");
        return first == std::string_view::npos ? std::string_view() : s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
    };
    Title title;
    bool inBlock = false;
    while (!fit.empty()) {
        const auto end = fit.find('\n');
        const std::string_view line = trim(fit.substr(0, end));
        fit.remove_prefix(end == std::string_view::npos ? fit.size() : end + 1);
        if (line.starts_with('[')) {
            if (inBlock) break;
            inBlock = lowerName(line.substr(0, line.find(']'))) == "[campaign";
            continue;
        }
        const auto equals = line.find('=');
        if (!inBlock || equals == std::string_view::npos || line.starts_with("//")) continue;
        // "st CampaignName": the type, then the key
        const std::string_view key = trim(line.substr(0, equals));
        const std::string name = lowerName(key.substr(key.find_last_of(" \t") + 1));
        std::string_view value = trim(line.substr(equals + 1));
        if (name == "nameid") {
            std::from_chars(value.data(), value.data() + value.size(), title.stringId);
        } else if (name == "campaignname" && value.starts_with('"')) {
            value.remove_prefix(1);
            title.text = value.substr(0, value.find('"'));
        }
    }
    return title;
}

}  // namespace mc2::campaigns
