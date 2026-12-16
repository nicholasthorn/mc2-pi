#include "ktx2.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace ktx2 {

namespace {

constexpr uint8_t kMagic[12] = { 0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n' };
constexpr size_t kLevelIndex = 80;          // after the header and the section index
constexpr size_t kLevelEntry = 24;          // offset, length, length when unpacked

uint32_t read32(std::span<const uint8_t> file, size_t at)
{
    return uint32_t(file[at]) | uint32_t(file[at + 1]) << 8 | uint32_t(file[at + 2]) << 16 |
           uint32_t(file[at + 3]) << 24;
}

uint64_t read64(std::span<const uint8_t> file, size_t at)
{
    return read32(file, at) | uint64_t(read32(file, at + 4)) << 32;
}

// the Vulkan format numbers a KTX2 file names its format by
bool formatOf(uint32_t vk, Format& out)
{
    switch (vk) {
    case 37: case 43:   out = { Codec::Rgba8, 1, 1, 4 }; return true;
    case 131: case 132: out = { Codec::Bc1Rgb, 4, 4, 8 }; return true;
    case 133: case 134: out = { Codec::Bc1Rgba, 4, 4, 8 }; return true;
    case 137: case 138: out = { Codec::Bc3, 4, 4, 16 }; return true;
    case 145: case 146: out = { Codec::Bc7, 4, 4, 16 }; return true;
    case 147: case 148: out = { Codec::Etc2Rgb8, 4, 4, 8 }; return true;
    case 149: case 150: out = { Codec::Etc2Rgb8A1, 4, 4, 8 }; return true;
    case 151: case 152: out = { Codec::Etc2Rgba8, 4, 4, 16 }; return true;
    default: break;
    }
    // ASTC: UNORM and sRGB in turn, for each block size
    static constexpr uint8_t kAstc[14][2] = { { 4, 4 }, { 5, 4 }, { 5, 5 }, { 6, 5 }, { 6, 6 }, { 8, 5 }, { 8, 6 },
        { 8, 8 }, { 10, 5 }, { 10, 6 }, { 10, 8 }, { 10, 10 }, { 12, 10 }, { 12, 12 } };
    if (vk >= 157 && vk <= 184) {
        const uint8_t* block = kAstc[(vk - 157) / 2];
        out = { Codec::Astc, block[0], block[1], 16 };
        return true;
    }
    return false;
}

std::string unusableFormat(uint32_t vk)
{
    if (vk == 0)
        return "a Basis Universal file: cook it to BC7, ASTC or ETC2 instead";
    if (vk >= 139 && vk <= 142)
        return "BC4 and BC5 hold normal or mask maps, which this renderer does not use";
    if (vk == 143 || vk == 144)
        return "BC6H (HDR) is not supported";
    return "Vulkan format " + std::to_string(vk) + " is not supported";
}

}

size_t Format::levelBytes(uint32_t width, uint32_t height) const
{
    return (size_t(width) + blockWidth - 1) / blockWidth * ((size_t(height) + blockHeight - 1) / blockHeight) *
           blockBytes;
}

bool isKtx2(std::span<const uint8_t> file)
{
    return file.size() >= sizeof(kMagic) && std::memcmp(file.data(), kMagic, sizeof(kMagic)) == 0;
}

bool parse(std::span<const uint8_t> file, Texture& out, std::string& error)
{
    out = Texture();
    const auto fail = [&](std::string why) {
        out = Texture();
        error = std::move(why);
        return false;
    };

    if (!isKtx2(file))
        return fail("not a KTX2 file");
    if (file.size() < kLevelIndex)
        return fail("the header is cut short");

    const uint32_t vkFormat = read32(file, 12);
    const uint32_t typeSize = read32(file, 16);
    const uint32_t width = read32(file, 20);
    const uint32_t height = read32(file, 24);
    const uint32_t depth = read32(file, 28);
    const uint32_t layers = read32(file, 32);
    const uint32_t faces = read32(file, 36);
    const uint32_t levelField = read32(file, 40);
    const uint32_t supercompression = read32(file, 44);

    if (!formatOf(vkFormat, out.format))
        return fail(unusableFormat(vkFormat));
    if (supercompression != 0)
        return fail("supercompression " + std::to_string(supercompression) + " is not supported: store the levels plain");
    if (typeSize != 1)
        return fail("type size " + std::to_string(typeSize) + " where 1 is expected");
    if (depth != 0 || layers != 0 || faces != 1)
        return fail("a 3D, array or cube texture, not a 2D one");
    if (width == 0 || height == 0 || width > kMaxSide || height > kMaxSide)
        return fail("size " + std::to_string(width) + "x" + std::to_string(height) + ", where 1 to " +
                    std::to_string(kMaxSide) + " a side is accepted");

    // 0 asks the reader to make the mip levels; the file holds one
    const uint32_t count = std::max(levelField, 1u);
    if (count > uint32_t(std::bit_width(std::max(width, height))))
        return fail(std::to_string(count) + " levels, more than the size has");
    const uint64_t dataStart = kLevelIndex + uint64_t(count) * kLevelEntry;
    if (file.size() < dataStart)
        return fail("the level index is cut short");

    out.levels.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const size_t entry = kLevelIndex + i * kLevelEntry;
        const uint64_t offset = read64(file, entry);
        const uint64_t length = read64(file, entry + 8);
        const uint64_t unpacked = read64(file, entry + 16);
        const uint32_t w = std::max(width >> i, 1u);
        const uint32_t h = std::max(height >> i, 1u);
        const std::string name = "level " + std::to_string(i);

        if (length != out.format.levelBytes(w, h) || unpacked != length)
            return fail(name + " has the wrong length");
        if (offset < dataStart || offset > file.size() || length > file.size() - offset)
            return fail(name + " is outside the file");
        const std::span<const uint8_t> data = file.subspan(size_t(offset), size_t(length));
        for (const Level& other : out.levels)
            if (data.data() < other.data.data() + other.data.size() && other.data.data() < data.data() + data.size())
                return fail(name + " overlaps another level");
        out.levels.push_back({ w, h, data });
    }
    return true;
}

}
