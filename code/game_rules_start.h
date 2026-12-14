// code/game_rules_start.h
//
// The rules a new campaign or a single mission starts from, and the
// GameRules keys options.cfg keeps when the game rewrites it
// (planning/future-features/GAME-RULES.md, part 2). Pure: the caller reads
// the files. Our side of the Vulkan remaster's CPrefs::directStartRules and
// snapshotValues (code/prefs_io.cpp at c5bc87466), without their add-on
// selection (GameRulesMods) and their newCampaignDefaults: a new campaign
// starts from stock (GAME-RULES.md, decision 3).
#pragma once

#include "game_rules.h"

#include <string>
#include <string_view>
#include <vector>

namespace mc2::rules {

// A mod's data/config/game_rules.cfg: the mod's id and the file's text.
struct ModRulesFile {
    std::string mod, text;
};

// Stock, then each mod's rule file (lowest priority first, so the highest
// mod's value wins), then the player's own options.cfg keys (cfgText, the
// file's text). report, when given, receives "mod '<id>' sets K=v ..." for
// each mod that set something and one line per bad entry, which is skipped.
inline GameRules startRules(const std::vector<ModRulesFile>& lowestFirst, std::string_view cfgText,
                            std::vector<std::string>* report = nullptr) {
    GameRules g;
    for (const ModRulesFile& file : lowestFirst) {
        std::vector<std::string> changed, problems;
        applyModRulesText(g, file.text, changed, problems);
        if (!report) continue;
        for (const std::string& p : problems)
            report->push_back("mod '" + file.mod + "' data/config/game_rules.cfg: bad entry " + p + ", skipped");
        if (!changed.empty()) {
            std::string line = "mod '" + file.mod + "' sets";
            for (const std::string& c : changed) line += " " + c;
            report->push_back(line);
        }
    }
    loadCfgText(g, cfgText);
    g.mods.clear();   // the remaster's add-on selection is not ours
    return g;
}

// Whether cfgText holds a line for key (case ignored, with or without the
// type letter); a commented-out line does not count.
inline bool cfgHasKey(std::string_view cfgText, std::string_view key) {
    while (!cfgText.empty()) {
        const std::size_t nl = cfgText.find('\n');
        const std::string_view line = detail::trim(cfgText.substr(0, nl));
        cfgText = nl == std::string_view::npos ? std::string_view{} : cfgText.substr(nl + 1);
        if (line.starts_with("//") || line.starts_with(';') || line.starts_with('#')) continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        std::string_view name = detail::trim(line.substr(0, eq));
        if (const std::size_t sp = name.find_last_of(" \t"); sp != std::string_view::npos) name = name.substr(sp + 1);
        if (detail::equalsNoCase(name, key)) return true;
    }
    return false;
}

// The GameRules lines options.cfg keeps: each rule whose value differs from
// baseline (stock with the mods' defaults), and each one the file already
// holds, so a player's explicit stock value under a mod that changes it
// stays explicit. A player who never wrote one gets none.
inline std::vector<CfgEntry> cfgEntriesToSave(const GameRules& g, const GameRules& baseline, std::string_view cfgText) {
    std::vector<CfgEntry> out;
    const std::vector<CfgEntry> now = cfgEntries(g), base = cfgEntries(baseline);
    for (std::size_t i = 0; i < now.size(); ++i) {
        if (now[i].type == 's') continue;   // GameRulesMods: the remaster's add-on selection
        if (now[i].text != base[i].text || cfgHasKey(cfgText, now[i].key)) out.push_back(now[i]);
    }
    return out;
}

}  // namespace mc2::rules
