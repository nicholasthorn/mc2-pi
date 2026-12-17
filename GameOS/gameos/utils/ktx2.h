#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// KTX2 texture files (planning/future-features/KTX2-GLTF.md): what the Vulkan
// remaster's content cooker writes, and the ASTC and ETC2 files the usual
// tools make for GLES. Mod data, so nothing in a file is trusted. Written from
// the Khronos KTX 2.0 specification. No GL: the formats map to GL's in
// utils/gl_utils.cpp.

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
};

struct Format {
    Codec codec = Codec::Rgba8;
    uint8_t blockWidth = 1;
    uint8_t blockHeight = 1;
    uint8_t blockBytes = 4;
    uint8_t astcSize = 0;       // ASTC: which of the 14 block sizes, in the order Vulkan and GL number them

    // a pixel of this format can be other than opaque
    bool hasAlpha() const { return codec != Codec::Bc1Rgb && codec != Codec::Etc2Rgb8; }
    // the bytes of a level of this size
    size_t levelBytes(uint32_t width, uint32_t height) const;
};

struct Level {
    uint32_t width = 0;
    uint32_t height = 0;
    std::span<const uint8_t> data;      // in the file's bytes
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
// of a kind the game has no use for. The levels point into file.
std::optional<Texture> parse(std::span<const uint8_t> file, std::string& error);

// Whether decode can read the format (ETC2 and ASTC it cannot).
bool canDecode(const Format& format);

// A level as RGBA8, top row first. Nothing if canDecode is false.
std::optional<std::vector<uint8_t>> decode(const Format& format, const Level& level);

}
