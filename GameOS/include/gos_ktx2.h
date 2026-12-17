#ifndef GOS_KTX2_H
#define GOS_KTX2_H

#include <cstdint>
#include <span>
#include <string>

// Why gos_NewTextureFromMemory cannot make a texture of this KTX2 file on this
// run's driver; "" when it can. editable: the texture will be locked and
// written to, as mech paint does, so its pixels must be readable. Needs the
// renderer. planning/future-features/KTX2-GLTF.md
std::string gos_Ktx2Problem(std::span<const uint8_t> file, bool editable);

#endif
