#include "cooked_texture.h"

#include "file.h"
#include "platform_str.h"

std::string cookedTextureFor (std::string_view name)
{
	constexpr size_t kExtension = 4;
	if ((name.size() < kExtension) || (S_strnicmp(name.data() + name.size() - kExtension, ".tga", kExtension) != 0))
		return std::string();
	std::string cooked(name.substr(0, name.size() - kExtension));
	cooked += ".ktx2";
	const long rank = fileRank(cooked);
	if ((rank == 0) || (rank <= fileRank(name)))
		return std::string();
	return cooked;
}

bool textureFileExists (std::string_view name)
{
	return (fileExists(std::string(name).c_str()) != 0) || !cookedTextureFor(name).empty();
}
