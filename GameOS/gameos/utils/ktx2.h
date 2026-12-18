#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// KTX2 texture files (planning/future-features/KTX2-GLTF.md): what the Vulkan
// remaster's content cooker writes, the ASTC and ETC2 files the usual tools
// make for GLES, and Basis Universal files (ETC1S or UASTC), which are
// transcoded at load to what the driver takes (ktx2_basis.cpp). Mod data, so
// nothing in a file is trusted. Written from the Khronos KTX 2.0
// specification. No GL: the formats map to GL's in utils/gl_utils.cpp.

namespace ktx2 {

// How the blocks are coded. sRGB files read as their plain twin: the renderer
// works in gamma space, and samples every texture as stored.
enum class Codec : uint8_t {
    Rgba8,
    Bc1Rgb,
    Bc1Rgba,
    Bc3,
    Bc7,
    Etc2Rgb8,
    Etc2Rgb8A1,
    Etc2Rgba8,
    Astc,       // LDR, any of the 14 block sizes
    // Basis Universal: never drawn as stored. transcode() turns it into one
    // of the codecs above.
    Etc1s,      // BasisLZ supercompression
    Uastc,      // LDR 4x4, stored plain or with Zstd
};

struct Format {
    Codec codec = Codec::Rgba8;
    uint8_t blockWidth = 1;
    uint8_t blockHeight = 1;
    uint8_t blockBytes = 4;
    uint8_t astcSize = 0;       // ASTC: which of the 14 block sizes, in the order Vulkan and GL number them
    bool opaque = false;        // a Basis file without alpha, and what it is transcoded to

    // a pixel of this format can be other than opaque
    bool hasAlpha() const { return !opaque && codec != Codec::Bc1Rgb && codec != Codec::Etc2Rgb8; }
    bool isBasis() const { return codec == Codec::Etc1s || codec == Codec::Uastc; }
    // the bytes of a level of this size (Basis: once unpacked, UASTC only)
    size_t levelBytes(uint32_t width, uint32_t height) const;
};

struct Level {
    uint32_t width = 0;
    uint32_t height = 0;
    std::span<const uint8_t> data;      // in the file's bytes; a Basis level as stored
};

struct Texture {
    Format format;
    std::vector<Level> levels;          // the full size first; never empty
};

// The largest side read: a bound on what a bad file can ask for, at what the
// smallest GPU (the Raspberry Pi 4's) takes, so that a mod works on all.
inline constexpr uint32_t kMaxSide = 4096;

// Whether the bytes start as a KTX2 file does.
bool isKtx2(std::span<const uint8_t> file);

// Reads a file. Nothing, with the reason in error, for one that is damaged or
// of a kind the game has no use for. The levels point into file. A Basis
// file's data format descriptor, ETC1S tables and level index are checked
// here, before the transcoder sees any of it.
std::optional<Texture> parse(std::span<const uint8_t> file, std::string& error);

// Whether decode can read the format (ETC2, ASTC and Basis it cannot).
bool canDecode(const Format& format);

// A level as RGBA8, top row first. Nothing if canDecode is false.
std::optional<std::vector<uint8_t>> decode(const Format& format, const Level& level);

// Basis Universal (ktx2_basis.cpp)

// The compressed formats a driver samples, one flag per kind.
struct DriverFormats {
    bool s3tc = false;      // BC1 to BC3
    bool bptc = false;      // BC7
    bool etc2 = false;
    bool astc = false;      // LDR
};

// What a Basis file is transcoded to. Bc and Etc2 take the variant with alpha
// only for a file that has alpha.
enum class Target : uint8_t { Rgba8, Bc, Bc7, Etc2, Astc4x4 };

// The best target the driver samples: BC7, else BC1 or BC3 on desktop GL; ASTC
// 4x4, else ETC2 on GLES; RGBA8 when none fits.
Target basisTarget(const DriverFormats& has, bool gles);

// Whether the driver samples what target makes.
bool targetSupported(const DriverFormats& has, Target target);

// Its name in the log
const char* targetName(Target target);

// A Basis file transcoded: levels in the format target makes, pointing into
// bytes (moving a Transcoded keeps them valid).
struct Transcoded {
    Texture texture;
    std::vector<uint8_t> bytes;
};

// Transcodes the file that parse read as texture: all its levels, or only the
// first. Nothing, with the reason in error, if the transcoder turns it down.
std::optional<Transcoded> transcode(std::span<const uint8_t> file, const Texture& texture, Target target,
                                    std::string& error, bool firstLevelOnly = false);

// The cheapest target to transcode a Basis file to only to check it: every
// block is still read.
Target checkTarget(const Format& format);

// Whether basePixels gives the format's first level: canDecode, or Basis.
bool canDecodeBase(const Format& format);

// The first level of the file that parse read as texture, as RGBA8: the
// stored bytes, decoded, or transcoded from Basis into scratch. Empty when
// canDecodeBase is false or the transcoder turns the file down.
std::span<const uint8_t> basePixels(std::span<const uint8_t> file, const Texture& texture,
                                    std::vector<uint8_t>& scratch);

}
