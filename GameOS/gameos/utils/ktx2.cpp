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

// supercompression schemes
constexpr uint32_t kBasisLz = 1;
constexpr uint32_t kZstd = 2;

// Basis Universal's data format descriptors: the colour models, and the
// descriptor's length with one sample and with two (ETC1S colour and alpha)
constexpr uint8_t kModelEtc1s = 163;
constexpr uint8_t kModelUastc = 166;
constexpr uint32_t kDfdOneSample = 44;
constexpr uint32_t kDfdTwoSamples = 60;

// ETC1S global data: a 20-byte header, then 20 bytes for each image
constexpr uint64_t kSgdHeader = 20;
constexpr uint64_t kSgdImage = 20;

uint32_t read16(std::span<const uint8_t> file, size_t at)
{
    return uint32_t(file[at]) | uint32_t(file[at + 1]) << 8;
}

uint32_t read32(std::span<const uint8_t> file, size_t at)
{
    return uint32_t(file[at]) | uint32_t(file[at + 1]) << 8 | uint32_t(file[at + 2]) << 16 |
           uint32_t(file[at + 3]) << 24;
}

uint64_t read64(std::span<const uint8_t> file, size_t at)
{
    return read32(file, at) | uint64_t(read32(file, at + 4)) << 32;
}

// whether [at, at + length) lies in a range of size bytes, without overflow
bool inside(uint64_t at, uint64_t length, uint64_t size)
{
    return at <= size && length <= size - at;
}

std::nullopt_t failWith(std::string& error, std::string why)
{
    error = std::move(why);
    return std::nullopt;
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
    if (vk >= 139 && vk <= 142)
        return "BC4 and BC5 hold normal or mask maps, which this renderer does not use";
    if (vk == 143 || vk == 144)
        return "BC6H (HDR) is not supported";
    return "Vulkan format " + std::to_string(vk) + " is not supported";
}

// A Basis Universal file (format 0): which of the two, from its data format
// descriptor, which the transcoder reads the same way.
std::optional<Format> basisFormat(std::span<const uint8_t> file, uint32_t supercompression, std::string& error)
{
    const uint32_t dfdAt = read32(file, 48), dfdLength = read32(file, 52);
    if (!inside(dfdAt, dfdLength, file.size()) || dfdLength < kDfdOneSample)
        return failWith(error, "the data format descriptor is outside the file or cut short");
    const std::span<const uint8_t> dfd = file.subspan(dfdAt, dfdLength);
    if (read32(dfd, 0) != dfdLength)
        return failWith(error, "the data format descriptor's length does not match the header");
    const uint8_t model = dfd[12];
    const uint8_t transfer = dfd[14];
    if (transfer != 1 && transfer != 2)
        return failWith(error, "transfer function " + std::to_string(transfer) + ", where linear or sRGB is expected");

    Format format;
    format.blockWidth = format.blockHeight = 4;
    if (model == kModelEtc1s) {
        if (supercompression != kBasisLz)
            return failWith(error, "ETC1S without BasisLZ supercompression");
        if (dfdLength != kDfdOneSample && dfdLength != kDfdTwoSamples)
            return failWith(error, "ETC1S with a data format descriptor of " + std::to_string(dfdLength) + " bytes");
        format.codec = Codec::Etc1s;
        format.blockBytes = 8;
        format.opaque = dfdLength == kDfdOneSample;     // a second sample holds alpha
        return format;
    }
    if (model == kModelUastc) {
        if (supercompression != 0 && supercompression != kZstd)
            return failWith(error, "UASTC with supercompression " + std::to_string(supercompression));
        if (dfdLength != kDfdOneSample)
            return failWith(error, "UASTC with a data format descriptor of " + std::to_string(dfdLength) + " bytes");
        // the sample's channel: RGBA (3) and RRRG (5) have alpha
        const uint8_t channel = dfd[31] & 15;
        format.codec = Codec::Uastc;
        format.blockBytes = 16;
        format.opaque = channel != 3 && channel != 5;
        return format;
    }
    return failWith(error, "a Basis Universal file of colour model " + std::to_string(model) +
                               ": only ETC1S and UASTC LDR are read (no HDR)");
}

// ETC1S: the global data holds the codebooks, then where each level's slices
// are within the level
bool checkEtc1sTables(std::span<const uint8_t> file, const Texture& texture, std::string& error)
{
    const uint64_t at = read64(file, 64), length = read64(file, 72);
    const uint64_t images = texture.levels.size();
    if (!inside(at, length, file.size()) || length < kSgdHeader + images * kSgdImage) {
        error = "the ETC1S tables are outside the file or cut short";
        return false;
    }
    const std::span<const uint8_t> sgd = file.subspan(size_t(at), size_t(length));
    const uint32_t endpoints = read16(sgd, 0);
    const uint32_t selectors = read16(sgd, 2);
    const uint64_t books = uint64_t(read32(sgd, 4)) + read32(sgd, 8) + read32(sgd, 12) + read32(sgd, 16);
    if (endpoints == 0 || selectors == 0 || kSgdHeader + images * kSgdImage + books > length) {
        error = "the ETC1S tables do not add up";
        return false;
    }
    for (size_t i = 0; i < images; ++i) {
        const size_t desc = size_t(kSgdHeader + i * kSgdImage);
        const uint64_t levelLength = texture.levels[i].data.size();
        const uint32_t rgbAt = read32(sgd, desc + 4), rgbLength = read32(sgd, desc + 8);
        const uint32_t alphaAt = read32(sgd, desc + 12), alphaLength = read32(sgd, desc + 16);
        if (rgbLength == 0 || !inside(rgbAt, rgbLength, levelLength) || !inside(alphaAt, alphaLength, levelLength) ||
            (alphaLength == 0) != texture.format.opaque) {
            error = "level " + std::to_string(i) + "'s ETC1S slices do not fit it";
            return false;
        }
    }
    return true;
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

    std::optional<Format> format;
    if (vkFormat == 0) {
        std::string why;
        format = basisFormat(file, supercompression, why);
        if (!format)
            return fail(why);
    } else {
        format = formatOf(vkFormat);
        if (!format)
            return fail(unusableFormat(vkFormat));
        if (supercompression != 0)
            return fail("supercompression " + std::to_string(supercompression) +
                        " is not supported here: store the levels plain");
    }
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
    // only ETC1S has global data
    if (format->codec != Codec::Etc1s && read64(file, 72) != 0)
        return fail("supercompression global data in a file that has none");

    // 0 asks the reader to make the mip levels; the file holds one. The
    // transcoder does not take 0.
    if (levelField == 0 && format->isBasis())
        return fail("a level count of 0, which a Basis Universal file may not have");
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

        // ETC1S says nothing of its unpacked length; Zstd unpacks to UASTC blocks
        bool lengthRight = length == out.format.levelBytes(w, h) && unpacked == length;
        if (out.format.codec == Codec::Etc1s)
            lengthRight = length != 0 && unpacked == 0;
        else if (supercompression == kZstd)
            lengthRight = length != 0 && unpacked == out.format.levelBytes(w, h);
        if (!lengthRight)
            return fail(name + " has the wrong length");
        if (offset < dataStart || !inside(offset, length, file.size()))
            return fail(name + " is outside the file");
        // the transcoder reads UASTC blocks in place, as 16-byte structs; the
        // KTX2 specification aligns them so
        if (out.format.codec == Codec::Uastc && supercompression != kZstd && offset % 16 != 0)
            return fail(name + " is not aligned to its 16-byte blocks");
        const std::span<const uint8_t> data = file.subspan(size_t(offset), size_t(length));
        for (const Level& other : out.levels)
            if (data.data() < other.data.data() + other.data.size() && other.data.data() < data.data() + data.size())
                return fail(name + " overlaps another level");
        out.levels.push_back({ w, h, data });
    }
    if (out.format.codec == Codec::Etc1s && !checkEtc1sTables(file, out, error))
        return std::nullopt;
    return out;
}

}
