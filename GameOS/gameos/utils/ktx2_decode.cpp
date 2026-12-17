// KTX2 levels to RGBA8, for a driver without the format and for code that
// reads a texture's pixels. The one translation unit holding bcdec
// (thirdparty/bcdec), so it keeps the legacy warning flags.

#include "ktx2.h"

#include <algorithm>
#include <cstring>

#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include "bcdec/bcdec.h"

namespace ktx2 {

bool canDecode(const Format& format)
{
    switch (format.codec) {
    case Codec::Rgba8:
    case Codec::Bc1Rgb:
    case Codec::Bc1Rgba:
    case Codec::Bc3:
    case Codec::Bc7:
        return true;
    default:
        return false;
    }
}

std::optional<std::vector<uint8_t>> decode(const Format& format, const Level& level)
{
    if (!canDecode(format) || level.data.size() != format.levelBytes(level.width, level.height))
        return std::nullopt;
    if (format.codec == Codec::Rgba8)
        return std::vector<uint8_t>(level.data.begin(), level.data.end());

    std::vector<uint8_t> rgba(size_t(level.width) * level.height * 4);
    const uint8_t* block = level.data.data();
    for (uint32_t y = 0; y < level.height; y += 4) {
        for (uint32_t x = 0; x < level.width; x += 4, block += format.blockBytes) {
            // bcdec reads and writes whole words; a file may hold a block anywhere
            alignas(16) uint8_t packed[16] = {};
            alignas(16) uint8_t pixels[4 * 4 * 4];
            std::memcpy(packed, block, format.blockBytes);
            switch (format.codec) {
            case Codec::Bc3: bcdec_bc3(packed, pixels, 16); break;
            case Codec::Bc7: bcdec_bc7(packed, pixels, 16); break;
            default:         bcdec_bc1(packed, pixels, 16); break;
            }
            if (format.codec == Codec::Bc1Rgb)      // its "transparent" black is opaque in this variant
                for (size_t i = 3; i < sizeof(pixels); i += 4)
                    pixels[i] = 255;
            const uint32_t w = std::min(level.width - x, 4u);
            const uint32_t h = std::min(level.height - y, 4u);
            for (uint32_t row = 0; row < h; ++row)
                std::memcpy(&rgba[(size_t(y + row) * level.width + x) * 4], &pixels[row * 16], w * 4);
        }
    }
    return rgba;
}

}
