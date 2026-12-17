#include "campaigncatalog.h"

#include "dstd.h"
#include "ffile.h"
#include "fastfile.h"
#include "gos_mods.h"
#include "mclib.h"
#include "paths.h"
#include "resource.h"
#include "utils/mod_layers.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

using mc2::campaigns::Campaign;

namespace {

// far above any campaign file: one that is bigger is not read for its title
constexpr unsigned long kMaxCampaignBytes = 4 << 20;

// The names of the .fit files in a folder, sorted.
std::vector<std::string> looseCampaigns(std::string_view dir)
{
    std::vector<std::string> names;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        try {
            std::error_code entryError;
            if (!it->is_regular_file(entryError)) continue;
            std::string name = mod_layers::stemWithExtension(it->path().filename().string(), ".fit");
            if (!name.empty()) names.push_back(std::move(name));
        } catch (const std::exception&) {
            // a name the narrow encoding cannot hold (Windows): not one of ours
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::string readLoose(std::string_view path)
{
    std::error_code ec;
    if (std::filesystem::file_size(std::filesystem::path(path), ec) >= kMaxCampaignBytes || ec) return {};
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    std::string text(std::istreambuf_iterator<char>(in), {});
    return text;
}

std::string readArchived(FastFile& archive, std::string_view entry)
{
    const std::string name(entry);
    const long handle = archive.openFast(elfHash(name.c_str()), name.c_str());
    if (handle == -1) return {};
    std::string text;
    const long size = archive.sizeFast(handle);
    if (size > 0 && static_cast<unsigned long>(size) < kMaxCampaignBytes) {
        text.resize(size);
        if (archive.readFast(handle, text.data(), size) != size) text.clear();
    }
    archive.closeFast(handle);
    return text;
}

std::string titleOf(std::string_view name, std::string_view fit)
{
    const mc2::campaigns::Title title = mc2::campaigns::titleIn(fit);
    if (title.stringId) {
        char text[256] = "";
        // a mod that is not running may have it in a table of its own: here it
        // is then another text, or gos_GetResourceString's word for none
        if (cLoadStringIfFits(title.stringId, text, sizeof(text)) && text[0] && std::string_view(text) != "missing string res") return text;
    }
    return title.text.empty() ? std::string(name) : title.text;
}

// Absolute, so that the running game's layers do not answer for it; "" for one
// the narrow encoding cannot hold (Windows).
std::string absolutePath(std::string_view path)
{
    try {
        return std::filesystem::absolute(std::filesystem::path(path)).string();
    } catch (const std::exception&) {
        return {};
    }
}

bool isFile(std::string_view path)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(std::filesystem::path(path), ec);
}

}  // namespace

std::vector<Campaign> campaignsOfGame(std::string_view game)
{
    const std::vector<std::string> layers = gos_ModLayersOf(game);
    std::vector<Campaign> out;
    mc2::campaigns::Listed listed;

    // loose files; a layer's copy of one is what the game would read
    std::vector<std::string> dirs = mod_layers::layerDirs(campaignPath, layers);
    dirs.insert(dirs.begin(), campaignPath);
    for (const std::string& dir : dirs)
        for (const std::string& name : looseCampaigns(dir))
            if (listed.add(name))
                out.push_back({name, titleOf(name, readLoose(mod_layers::resolve(campaignPath + name + ".fit", layers, isFile)))});

    // then the archives: the running game's are open, and serve where the
    // other game reads the same file
    const auto loose = std::ssize(out);
    const auto addFrom = [&](FastFile& archive) {
        const FILE_HANDLE* entries = archive.getFilesInfo();
        for (long i = 0; entries && i < archive.getNumFiles(); ++i) {
            if (!entries[i].pfe) continue;
            const std::string_view entry = entries[i].pfe->name;
            const std::string name = mc2::campaigns::nameInArchive(entry, campaignPath);
            if (!name.empty() && listed.add(name)) out.push_back({name, titleOf(name, readArchived(archive, entry))});
        }
    };
    for (long f = 0; fastFiles && f < numFastFiles; ++f) {
        if (!fastFiles[f]) continue;
        const std::string path = mod_layers::resolve(fastFiles[f]->getFileName(), layers, isFile);
        if (path == gos_ResolveReadPath(fastFiles[f]->getFileName())) {
            addFrom(*fastFiles[f]);
            continue;
        }
        const std::string absolute = absolutePath(path);
        FastFile archive;
        if (isFile(absolute) && archive.open(absolute.c_str()) == NO_ERR) addFrom(archive);
    }
    // stock's two first, in their order
    const auto rank = [](const Campaign& c) { return c.file == "campaign" ? 0 : c.file == "tutorial" ? 1 : 2; };
    std::stable_sort(out.begin() + loose, out.end(), [&](const Campaign& a, const Campaign& b) { return rank(a) < rank(b); });
    return out;
}
