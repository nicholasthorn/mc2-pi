// code/campaign_list.h
//
// The pure part of listing a game's campaigns (code/campaigncatalog.cpp does
// the reading): which names count, each once, and the title in a campaign
// file. Also the campaign a restart is to start (StartOnBoot in options.cfg,
// planning/future-features/OPTIONS-AND-PICKER.md).
#pragma once

#include <cctype>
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
inline std::string lowerName(std::string_view name) {
    std::string key(name);
    for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return key;
}

// A campaign file's name that is safe to put in a path: one name, no folder.
// options.cfg and the mods are files anyone can edit.
constexpr std::string_view::size_type kMaxName = 124;
inline bool validName(std::string_view name) {
    return !name.empty() && name.size() < kMaxName && name[0] != '.' && name.find_first_of("/\\:*?\"<>|\n\r") == std::string_view::npos;
}

// The campaign an archive's entry is, "" for any other file:
// "data/campaign/reap3.fit" is "reap3". folder ends in '/'; the entry may be
// spelt with '\' and in any case.
inline std::string nameInArchive(std::string_view entry, std::string_view folder) {
    constexpr std::string_view ext = ".fit";
    std::string path = lowerName(entry);
    for (char& c : path)
        if (c == '\\') c = '/';
    if (path.size() <= folder.size() + ext.size() || !path.starts_with(lowerName(folder)) || !path.ends_with(ext)) return {};
    const std::string name = path.substr(folder.size(), path.size() - folder.size() - ext.size());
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
        std::string_view key = trim(line.substr(0, equals));
        key = key.substr(key.find_last_of(" \t") + 1);
        std::string_view value = trim(line.substr(equals + 1));
        if (key == "NameID") {
            std::from_chars(value.data(), value.data() + value.size(), title.stringId);
        } else if (key == "CampaignName" && value.starts_with('"')) {
            value.remove_prefix(1);
            title.text = value.substr(0, value.find('"'));
        }
    }
    return title;
}

}  // namespace mc2::campaigns
