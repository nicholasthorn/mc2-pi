#include "mod_picker.h"

#include <algorithm>
#include <cctype>

namespace mod_picker {

namespace {

bool space(char c)
{
    return c == ' ' || c == '\t';
}

std::string lower(std::string s)
{
    for (char& c : s)
        c = (char)tolower((unsigned char)c);
    return s;
}

// value of `st <key> = "<value>"` on this line, or false
bool stValue(const std::string& line, const std::string& key, std::string& value)
{
    size_t i = 0;
    while (i < line.size() && space(line[i]))
        ++i;
    if (line.compare(i, 3, "st ") != 0)
        return false;
    i += 3;
    while (i < line.size() && space(line[i]))
        ++i;
    if (line.compare(i, key.size(), key) != 0)
        return false;
    i += key.size();
    while (i < line.size() && space(line[i]))
        ++i;
    if (i >= line.size() || line[i] != '=')
        return false;
    ++i;
    while (i < line.size() && space(line[i]))
        ++i;
    if (i >= line.size() || line[i] != '"')
        return false;
    const size_t close = line.find('"', i + 1);
    if (close == std::string::npos)
        return false;
    value = line.substr(i + 1, close - i - 1);
    return true;
}

}

std::string optionsActiveMod(const std::string& optionsText)
{
    size_t at = 0;
    while (at < optionsText.size()) {
        size_t end = optionsText.find('\n', at);
        if (end == std::string::npos)
            end = optionsText.size();
        std::string line = optionsText.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        std::string value;
        if (stValue(line, "ActiveMod", value))
            return value == "-" ? std::string() : value;
    }
    return std::string();
}

std::vector<Entry> entries(const std::vector<Folder>& folders, const std::string& stockLabel)
{
    std::vector<Entry> games;
    for (const Folder& f : folders) {
        if (!mod_layers::validId(f.name))
            continue;
        if (f.hasManifest && f.manifest.type == "dependency")
            continue;
        Entry e;
        e.id = f.name;
        e.label = (f.hasManifest && !f.manifest.name.empty()) ? f.manifest.name : f.name;
        if (f.hasManifest) {
            e.description = f.manifest.description;
            e.version = f.manifest.version;
        }
        games.push_back(e);
    }
    std::stable_sort(games.begin(), games.end(), [](const Entry& a, const Entry& b) {
        const std::string la = lower(a.label), lb = lower(b.label);
        return la != lb ? la < lb : a.id < b.id;
    });
    Entry stock;
    stock.label = stockLabel;
    games.insert(games.begin(), stock);
    return games;
}

bool hasGames(const std::vector<Entry>& list)
{
    return std::any_of(list.begin(), list.end(), [](const Entry& e) { return !e.id.empty(); });
}

std::vector<std::string> restartArgs(const std::vector<std::string>& args)
{
    std::vector<std::string> out;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0 && args[i] == "-mod") {
            ++i;   // and its id
            continue;
        }
        out.push_back(args[i]);
    }
    return out;
}

std::vector<std::string> saveDirs(const std::string& userDir, const std::string& activeMod)
{
    std::string base = userDir;
    if (!base.empty() && (base.back() == '/' || base.back() == '\\'))
        base.pop_back();
    if (activeMod.empty())
        return { base + "/savegame/" };
    return { base + "/mods/", base + "/mods/" + activeMod + "/", base + "/mods/" + activeMod + "/savegame/" };
}

}
