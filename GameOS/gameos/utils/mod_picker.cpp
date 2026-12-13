#include "mod_picker.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <optional>

namespace mod_picker {

namespace {

bool space(char c)
{
    return c == ' ' || c == '\t';
}

std::string lower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}

// value of `st <key> = "<value>"` on this line, if it is one
std::optional<std::string> stValue(std::string_view line, std::string_view key)
{
    size_t i = 0;
    while (i < line.size() && space(line[i]))
        ++i;
    if (line.compare(i, 3, "st ") != 0)
        return std::nullopt;
    i += 3;
    while (i < line.size() && space(line[i]))
        ++i;
    if (line.compare(i, key.size(), key) != 0)
        return std::nullopt;
    i += key.size();
    while (i < line.size() && space(line[i]))
        ++i;
    if (i >= line.size() || line[i] != '=')
        return std::nullopt;
    ++i;
    while (i < line.size() && space(line[i]))
        ++i;
    if (i >= line.size() || line[i] != '"')
        return std::nullopt;
    const size_t close = line.find('"', i + 1);
    if (close == std::string_view::npos)
        return std::nullopt;
    return std::string(line.substr(i + 1, close - i - 1));
}

}

std::string optionsActiveMod(std::string_view optionsText)
{
    size_t at = 0;
    while (at < optionsText.size()) {
        size_t end = optionsText.find('\n', at);
        if (end == std::string_view::npos)
            end = optionsText.size();
        std::string_view line = optionsText.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (const std::optional<std::string> value = stValue(line, "ActiveMod"))
            return *value == "-" ? std::string() : *value;
    }
    return std::string();
}

std::vector<Entry> entries(const std::vector<Folder>& folders, std::string_view stockLabel)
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
    stock.label = std::string(stockLabel);
    games.insert(games.begin(), stock);
    return games;
}

bool hasGames(const std::vector<Entry>& list)
{
    return std::any_of(list.begin(), list.end(), [](const Entry& e) { return !e.id.empty(); });
}

std::vector<std::string> restartArgs(const std::vector<std::string>& args)
{
    // flags of this run, and what follows them: always one value, or a
    // number when there is one (as code/mechcmd2.cpp reads them)
    enum class Value { None, One, Number };
    struct RunFlag {
        const char* name;
        Value value;
    };
    static const RunFlag runFlags[] = {
        { "-mod", Value::One },     { "-mission", Value::One },  { "-netjoin", Value::One },
        { "-netcall", Value::One }, { "-nethost", Value::Number }, { "-netlisten", Value::Number },
        { "-netlobby", Value::None },
    };
    std::vector<std::string> out;
    for (size_t i = 0; i < args.size(); ++i) {
        const RunFlag* flag = nullptr;
        if (i > 0)
            for (const RunFlag& f : runFlags)
                if (lower(args[i]) == f.name)
                    flag = &f;
        if (!flag) {
            out.push_back(args[i]);
            continue;
        }
        const bool next = i + 1 < args.size();
        if ((flag->value == Value::One && next) ||
            (flag->value == Value::Number && next && isdigit(static_cast<unsigned char>(args[i + 1][0]))))
            ++i;   // and its value
    }
    return out;
}

std::string spawnArgument(std::string_view arg)
{
    if (!arg.empty() && arg.find_first_of(" \t\"") == std::string_view::npos)
        return std::string(arg);
    std::string out = "\"";
    const auto escapes = [&out](size_t n) {
        while (n--)
            out += '\\';
    };
    size_t backslashes = 0;
    for (const char c : arg) {
        switch (c) {
        case '\\':
            ++backslashes;
            continue;
        case '"':
            escapes(backslashes * 2 + 1);   // each backslash doubled, one for the quote
            break;
        default:
            escapes(backslashes);
        }
        backslashes = 0;
        out += c;
    }
    escapes(backslashes * 2);   // doubled before the closing quote
    out += '"';
    return out;
}

std::string saveDir(std::string_view userDir, std::string_view activeMod)
{
    // a trailing separator on userDir adds none
    std::filesystem::path dir(userDir);
    if (!activeMod.empty())
        dir = dir / "mods" / activeMod;
    return (dir / "savegame" / "").generic_string();   // "" adds the trailing separator
}

}
