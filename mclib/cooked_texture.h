#ifndef COOKED_TEXTURE_H
#define COOKED_TEXTURE_H

#include <string>
#include <string_view>

// Cooked textures: <name>.ktx2 beside <name>.tga, the Vulkan remaster's rule
// (planning/future-features/KTX2-GLTF.md). It is read when the TGA is absent or
// comes from a lower place than it does: a mod's .ktx2 replaces the base
// game's TGA, and a loose one replaces the archives'. Side by side the TGA is
// read, so that art edited after it was cooked still shows.

// The .ktx2 to read in place of the texture name; "" to read name itself.
std::string cookedTextureFor (std::string_view name);

// Whether the texture name can be read, as itself or cooked.
bool textureFileExists (std::string_view name);

#endif
