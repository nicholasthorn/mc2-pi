#include "terrain_cache.h"

#include "file.h"
#include "gos_mods.h"
#include "mc2format.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace
{

// The files of one mod that transitions are painted from, as text that changes
// with any of them: name, size and time. Empty when the mod has none.
std::string tilesOf (const fs::path& textures, long tileSize)
{
	std::vector<std::string> found;
	const auto add = [&found, &textures] (const fs::directory_entry& entry)
	{
		std::error_code ec;
		if (!entry.is_regular_file(ec))
			return;
		const auto size = entry.file_size(ec);
		const auto time = static_cast<int64_t>(entry.last_write_time(ec).time_since_epoch().count());
		// UTF-8: on Windows a name the system code page cannot hold would throw
		const std::u8string name = entry.path().lexically_relative(textures).generic_u8string();
		found.push_back(std::string(name.begin(), name.end()) + mc2::fmt::format(" {} {}\n", size, time));
	};
	std::error_code ec;
	add(fs::directory_entry(textures / "textures.fit", ec));
	add(fs::directory_entry(textures / ".." / ".." / "textures.fst", ec));
	for (long mip = 0; mip < 4; mip++)
		for (const char* kind : { "", "mask", "overlays" })
			for (fs::directory_iterator it(textures / (std::to_string(tileSize >> mip) + kind), ec), end; !ec && it != end; it.increment(ec))
				add(*it);
	std::sort(found.begin(), found.end());
	std::string all;
	for (const std::string& line : found)
		all += line;
	return all;
}

// FNV-1a
uint64_t hashOf (std::string_view text)
{
	uint64_t h = 14695981039346656037ull;
	for (const char c : text)
		h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
	return h;
}

} // namespace

TerrainCache terrainCacheFor (std::string_view textureFolder, std::string_view list, long tileSize)
{
	TerrainCache cache;
	cache.folder = textureFolder;
	const std::vector<std::string> layers = gos_ModLayersOf(gos_ActiveModId());
	if (layers.empty())
		return cache;

	const fs::path mods = "mods";
	std::string sources = std::to_string(tileSize);
	long highest = 0;       // fileRank of the highest mod with some of the files
	for (size_t i = 0; i < layers.size(); i++)
	{
		const std::string tiles = tilesOf(mods / layers[i] / textureFolder, tileSize);
		if (tiles.empty())
			continue;
		sources += "\n" + layers[i] + "\n" + tiles;
		if (highest == 0)
			highest = FILE_RANK_GAME_FOLDER + static_cast<long>(layers.size() - i);
	}
	cache.folder = (mods / layers.front() / "cache").generic_string() + mc2::fmt::format("/terrain-{:016x}/", hashOf(sources));
	cache.shippedListGood = fileRank(list) >= highest;
	return cache;
}
