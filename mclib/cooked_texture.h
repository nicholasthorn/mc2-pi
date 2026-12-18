#ifndef COOKED_TEXTURE_H
#define COOKED_TEXTURE_H

#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

// Cooked textures: <name>.ktx2 beside <name>.tga, the Vulkan remaster's rule
// (planning/future-features/KTX2-GLTF.md). It is read when the TGA is absent or
// comes from a lower place than it does: a mod's .ktx2 replaces the base
// game's TGA, and a loose one replaces the archives'. Side by side the TGA is
// read, so that art edited after it was cooked still shows.

// The .ktx2 to read in place of the texture name; "" to read name itself.
std::string cookedTextureFor (std::string_view name);

// Whether the texture name can be read, as itself or cooked.
bool textureFileExists (std::string_view name);

// Whether each cooked file can stand in for its texture, worked out once per
// texture and kind of use: the check transcodes a Basis file, and terrain
// detail and water textures are checked before they are loaded as well.
// Cleared when the textures are flushed, at the end of each mission.
class CookedTextureVerdicts
{
public:
	// The cooked file's problem, "" when it can be used: problem() runs on the
	// first ask for name and painted, and its answer is kept for later ones.
	template <class Problem>
	const std::string& find (std::string_view name, bool painted, Problem&& problem)
	{
		std::string key(painted ? "p:" : "u:");
		key += name;
		auto [entry, added] = verdicts.try_emplace(std::move(key));
		auto& [texture, verdict] = *entry;
		if (added)
			verdict = problem();
		return verdict;
	}

	void clear () { verdicts.clear(); }

private:
	std::unordered_map<std::string, std::string> verdicts;
};

#endif
