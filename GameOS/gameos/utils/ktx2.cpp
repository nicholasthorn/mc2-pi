#include "ktx2.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <iterator>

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
std::optional<Format> formatOf(uint32_t vk)
{
    switch (vk) {
    case 37: case 43:   return Format{ Codec::Rgba8, 1, 1, 4 };
    case 131: case 132: return Format{ Codec::Bc1Rgb, 4, 4, 8 };
    case 133: case 134: return Format{ Codec::Bc1Rgba, 4, 4, 8 };
    case 137: case 138: return Format{ Codec::Bc3, 4, 4, 16 };
    case 145: case 146: return Format{ Codec::Bc7, 4, 4, 16 };
    case 147: case 148: return Format{ Codec::Etc2Rgb8, 4, 4, 8 };
    case 149: case 150: return Format{ Codec::Etc2Rgb8A1, 4, 4, 8 };
    case 151: case 152: return Format{ Codec::Etc2Rgba8, 4, 4, 16 };
    default: break;
    }
    // ASTC: UNORM and sRGB in turn, for each block size
    static constexpr uint8_t kAstc[14][2] = { { 4, 4 }, { 5, 4 }, { 5, 5 }, { 6, 5 }, { 6, 6 }, { 8, 5 }, { 8, 6 },
        { 8, 8 }, { 10, 5 }, { 10, 6 }, { 10, 8 }, { 10, 10 }, { 12, 10 }, { 12, 12 } };
    if (vk >= 157 && vk <= 184) {
        const uint8_t size = uint8_t((vk - 157) / 2);
        return Format{ Codec::Astc, kAstc[size][0], kAstc[size][1], 16, size };
    }
    return std::nullopt;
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

std::optional<Texture> parse(std::span<const uint8_t> file, std::string& error)
{
    const auto fail = [&](std::string why) {
        error = std::move(why);
        return std::nullopt;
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

    const std::optional<Format> format = formatOf(vkFormat);
    if (!format)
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

    const uint64_t keysAt = read32(file, 56), keysLength = read32(file, 60);
    if (keysLength != 0) {
        if (keysAt + keysLength > file.size())
            return fail("the key/value data is outside the file");
        // "rd" is right, then down; a file without the key is stored so
        static constexpr uint8_t kOrientation[] = "KTXorientation";
        const std::span<const uint8_t> keys = file.subspan(size_t(keysAt), size_t(keysLength));
        const auto found = std::search(keys.begin(), keys.end(), std::begin(kOrientation), std::end(kOrientation));
        const size_t value = size_t(found - keys.begin()) + sizeof(kOrientation);
        if (found != keys.end() && (value + 2 > keys.size() || keys[value] != 'r' || keys[value + 1] != 'd'))
            return fail("the bottom row is first: cook it with the top row first");
    }

    // 0 asks the reader to make the mip levels; the file holds one
    const uint32_t count = std::max(levelField, 1u);
    if (count > uint32_t(std::bit_width(std::max(width, height))))
        return fail(std::to_string(count) + " levels, more than the size has");
    const uint64_t dataStart = kLevelIndex + uint64_t(count) * kLevelEntry;
    if (file.size() < dataStart)
        return fail("the level index is cut short");

    Texture out;
    out.format = *format;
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
    return out;
}

}
