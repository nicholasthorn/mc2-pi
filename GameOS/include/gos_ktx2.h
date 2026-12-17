#ifndef GOS_KTX2_H
#define GOS_KTX2_H

#include <cstdint>
#include <span>
#include <string>

// Why gos_NewTextureFromMemory cannot make a texture of this KTX2 file on this
// run's driver; "" when it can. painted: the game will look for mask colours
// in it and replace them, so nothing but lossless RGBA8 will do. Needs the
// renderer. planning/future-features/KTX2-GLTF.md
std::string gos_Ktx2Problem(std::span<const uint8_t> file, bool painted);

#endif
