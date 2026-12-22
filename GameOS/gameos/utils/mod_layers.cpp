#include "mod_layers.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>

namespace mod_layers {

namespace {

// A small JSON reader: enough to take strings and arrays of strings out of
// one object and to step over any other value.
class Json {
public:
    explicit Json(const std::string& text) : s_(text) {
        if (s_.compare(0, 3, "\xEF\xBB\xBF") == 0)
            p_ = 3;
    }

    bool fail(std::string& error, const char* what) {
        error = std::string(what) + " at byte " + std::to_string(p_);
        return false;
    }

    void space() {
        while (p_ < s_.size() && (s_[p_] == ' ' || s_[p_] == '\t' || s_[p_] == '\r' || s_[p_] == '\n'))
            ++p_;
    }

    bool peek(char c) {
        space();
        return p_ < s_.size() && s_[p_] == c;
    }

    bool take(char c) {
        if (!peek(c))
            return false;
        ++p_;
        return true;
    }

    bool atEnd() {
        space();
        return p_ == s_.size();
    }

    static void appendUtf8(std::string& out, uint32_t cp) {
        if (cp < 0x80) {
            out += char(cp);
        } else if (cp < 0x800) {
            out += char(0xC0 | (cp >> 6));
            out += char(0x80 | (cp & 0x3F));
        } else {
            out += char(0xE0 | (cp >> 12));
            out += char(0x80 | ((cp >> 6) & 0x3F));
            out += char(0x80 | (cp & 0x3F));
        }
    }

    bool string(std::string& out) {
        out.clear();
        if (!take('"'))
            return false;
        while (p_ < s_.size()) {
            const char c = s_[p_++];
            if (c == '"')
                return true;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (p_ >= s_.size())
                return false;
            const char e = s_[p_++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                if (p_ + 4 > s_.size())
                    return false;
                uint32_t cp = 0;
                for (int i = 0; i < 4; ++i) {
                    const char h = s_[p_++];
                    cp <<= 4;
                    if (h >= '0' && h <= '9') cp |= uint32_t(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= uint32_t(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= uint32_t(h - 'A' + 10);
                    else return false;
                }
                appendUtf8(out, cp);   // a surrogate pair stays two code units: names only
                break;
            }
            default:
                return false;
            }
        }
        return false;
    }

    // any value, thrown away
    bool skip(int depth) {
        if (depth > 64)
            return false;
        space();
        if (p_ >= s_.size())
            return false;
        const char c = s_[p_];
        if (c == '"') {
            std::string ignored;
            return string(ignored);
        }
        if (c == '{' || c == '[') {
            const char close = c == '{' ? '}' : ']';
            ++p_;
            if (take(close))
                return true;
            for (;;) {
                if (c == '{') {
                    std::string key;
                    if (!string(key) || !take(':'))
                        return false;
                }
                if (!skip(depth + 1))
                    return false;
                if (take(close))
                    return true;
                if (!take(','))
                    return false;
            }
        }
        // a number, true, false or null
        const size_t start = p_;
        while (p_ < s_.size() && (std::isalnum((unsigned char)s_[p_]) || s_[p_] == '-' || s_[p_] == '+' || s_[p_] == '.'))
            ++p_;
        if (p_ == start)
            return false;
        const std::string word = s_.substr(start, p_ - start);
        if (word == "true" || word == "false" || word == "null")
            return true;
        return std::isdigit((unsigned char)word[0]) || word[0] == '-';
    }

    bool stringArray(std::vector<std::string>& out) {
        out.clear();
        if (!take('['))
            return false;
        if (take(']'))
            return true;
        for (;;) {
            std::string item;
            if (!peek('"') || !string(item))
                return false;
            out.push_back(item);
            if (take(']'))
                return true;
            if (!take(','))
                return false;
        }
    }

private:
    const std::string& s_;
    size_t p_ = 0;
};

bool isLayerChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
}


// Where layer id keeps the game folder's path norm.
std::string layerPath(std::string_view id, std::string_view norm) {
    return std::string("mods/").append(id).append("/").append(norm);
}

}

bool parseManifest(const std::string& text, Manifest& out, std::string& error)
{
    out = Manifest();
    Json j(text);
    if (!j.take('{'))
        return j.fail(error, "mod.json is not a JSON object");
    if (!j.take('}')) {
        for (;;) {
            std::string key;
            if (!j.peek('"') || !j.string(key))
                return j.fail(error, "expected a key");
            if (!j.take(':'))
                return j.fail(error, "expected ':'");
            std::string* field = nullptr;
            if (key == "schema") field = &out.schema;
            else if (key == "id") field = &out.id;
            else if (key == "name") field = &out.name;
            else if (key == "version") field = &out.version;
            else if (key == "type") field = &out.type;
            else if (key == "description") field = &out.description;
            if (field) {
                if (!j.peek('"') || !j.string(*field))
                    return j.fail(error, ("\"" + key + "\" must be a string").c_str());
            } else if (key == "dependencies") {
                if (!j.stringArray(out.dependencies))
                    return j.fail(error, "\"dependencies\" must be an array of strings");
            } else if (!j.skip(0)) {
                return j.fail(error, ("bad value for \"" + key + "\"").c_str());
            }
            if (j.take('}'))
                break;
            if (!j.take(','))
                return j.fail(error, "expected ',' or '}'");
        }
    }
    if (!j.atEnd())
        return j.fail(error, "text after the object");
    return true;
}

std::string lower(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool validId(const std::string& id)
{
    if (id.empty() || id[0] == '.' || id[0] == '-' || id[0] == '_')
        return false;
    return std::all_of(id.begin(), id.end(), isLayerChar);
}

std::vector<std::string> splitList(const std::string& list)
{
    std::vector<std::string> out;
    size_t i = 0;
    while (i <= list.size()) {
        size_t j = list.find_first_of(",;", i);
        if (j == std::string::npos)
            j = list.size();
        std::string item = list.substr(i, j - i);
        const size_t a = item.find_first_not_of(" \t");
        const size_t b = item.find_last_not_of(" \t");
        if (a != std::string::npos)
            out.push_back(item.substr(a, b - a + 1));
        i = j + 1;
    }
    return out;
}

std::vector<std::string> layerOrder(const std::string& active, const DepsOf& depsOf,
                                    const std::vector<std::string>& envDeps)
{
    const bool hasActive = validId(active);
    std::vector<std::string> deps;
    auto add = [&](const std::string& id) {
        if (validId(id) && !(hasActive && id == active) && std::find(deps.begin(), deps.end(), id) == deps.end())
            deps.push_back(id);
    };
    if (hasActive)
        for (const std::string& id : depsOf(active))
            add(id);
    for (const std::string& id : envDeps)
        add(id);

    // Each mod's own dependencies go right below it. One listed above its
    // dependent moves down; the move count ends a cycle.
    for (size_t i = 0, moves = 0; i < deps.size() && moves < 64; ++i) {
        const std::string parent = deps[i];
        size_t insertAt = i + 1;
        for (const std::string& sub : depsOf(parent)) {
            if (!validId(sub) || sub == parent || (hasActive && sub == active))
                continue;
            auto at = std::find(deps.begin(), deps.end(), sub);
            const size_t pos = size_t(at - deps.begin());
            if (at != deps.end() && pos > i)
                continue;
            if (at != deps.end()) {
                deps.erase(at);
                --i;
                --insertAt;
                ++moves;
            }
            deps.insert(deps.begin() + std::ptrdiff_t(insertAt), sub);
            ++insertAt;
        }
    }

    std::vector<std::string> order;
    if (hasActive)
        order.push_back(active);
    order.insert(order.end(), deps.begin(), deps.end());
    return order;
}

bool layerable(const std::string& path, std::string& norm)
{
    norm.clear();
    if (path.empty() || path[0] == '/' || path[0] == '\\')
        return false;
    if (path.size() >= 2 && path[1] == ':')
        return false;
    std::string part;
    std::vector<std::string> parts;
    for (size_t i = 0; i <= path.size(); ++i) {
        const char c = i < path.size() ? path[i] : '/';
        if (c != '/' && c != '\\') {
            part += c;
            continue;
        }
        if (part == "..")
            return false;
        if (!part.empty() && part != ".")
            parts.push_back(part);
        part.clear();
    }
    if (parts.empty())
        return false;
    for (size_t i = 0; i < parts.size(); ++i)
        norm += (i ? "/" : "") + parts[i];
    const std::string low = lower(norm);
    if (low == "options.cfg" || low == "system.cfg")
        return false;
    // the folders themselves too (a listing asks for "data/savegame")
    if (low == "data/savegame" || low.compare(0, 14, "data/savegame/") == 0)
        return false;
    if (low == "mods" || low.compare(0, 5, "mods/") == 0)
        return false;
    return true;
}

// the first layer that has path, and its file there; layers.size() for none
static size_t firstLayer(std::string_view path, const std::vector<std::string>& layers,
                         const std::function<bool(const std::string&)>& exists, std::string& found)
{
    std::string norm;
    if (layers.empty() || !layerable(std::string(path), norm))
        return layers.size();
    for (size_t i = 0; i < layers.size(); ++i) {
        found = layerPath(layers[i], norm);
        if (exists(found))
            return i;
    }
    return layers.size();
}

int layerOf(std::string_view path, const std::vector<std::string>& layers,
            const std::function<bool(const std::string&)>& exists)
{
    std::string found;
    return int(layers.size() - firstLayer(path, layers, exists, found));
}

std::string resolve(const std::string& path, const std::vector<std::string>& layers,
                    const std::function<bool(const std::string&)>& exists)
{
    std::string found;
    return firstLayer(path, layers, exists, found) < layers.size() ? found : path;
}

std::string cachePath(const std::string& path, const std::vector<std::string>& layers)
{
    std::string norm;
    if (layers.empty() || !layerable(std::string(path), norm))
        return path;
    return layerPath(layers.front(), norm);
}

std::string cachePathBeside(std::string_view path, std::string_view source, const std::vector<std::string>& layers,
                            const std::function<bool(const std::string&)>& exists)
{
    std::string norm, found;
    const size_t layer = firstLayer(source, layers, exists, found);
    if (layer == layers.size() || !layerable(std::string(path), norm))
        return std::string(path);
    return layerPath(layers[layer], norm);
}

std::vector<std::string> layerDirs(std::string_view dir, const std::vector<std::string>& layers)
{
    std::vector<std::string> out;
    std::string norm;
    if (!layerable(std::string(dir), norm))
        return out;
    for (const std::string& id : layers)
        out.push_back(layerPath(id, norm) + "/");
    return out;
}

std::string stemWithExtension(std::string_view name, std::string_view ext)
{
    if (ext.empty() || name.size() <= ext.size() ||
        lower(std::string(name.substr(name.size() - ext.size()))) != lower(std::string(ext)))
        return std::string();
    return std::string(name.substr(0, name.size() - ext.size()));
}

}
