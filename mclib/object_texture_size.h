#ifndef OBJECT_TEXTURE_SIZE_H
#define OBJECT_TEXTURE_SIZE_H

#include <string>
#include <string_view>
#include <unordered_map>

// Which size's folder holds an object texture (objectTextureName), worked out
// once per texture. A map asks for the same few hundred names once for every
// tree and building on it, and each ask looks in every mod, on the disk and in
// every archive; for a texture that is nowhere (the stock tree clumps), at all
// six sizes. Cleared when the textures are flushed, before each mission.
class ObjectTextureSizes
{
public:
	// The configured size if the texture is there, else the largest that has
	// it, else 0. exists(size) looks in one folder.
	template <class Exists>
	static int search (int configured, Exists&& exists)
	{
		if (exists(configured))
			return configured;
		for (const int size : { 512, 256, 128, 64, 32, 16 })
			if ((size != configured) && exists(size))
				return size;
		return 0;
	}

	// The same, searched on the first ask for name at this configured size.
	template <class Exists>
	int find (std::string_view name, int configured, Exists&& exists)
	{
		std::string key = std::to_string(configured);
		key += ':';
		key += name;
		if (!sizes.contains(key))
			sizes.emplace(key, search(configured, exists));
		return sizes.at(key);
	}

	void clear () { sizes.clear(); }

private:
	std::unordered_map<std::string, int> sizes;
};

#endif
