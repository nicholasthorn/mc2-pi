// Basis Universal KTX2 files (ETC1S and UASTC) transcoded at load, through
// Binomial's transcoder (thirdparty/basisu), to a format the driver samples.
// parse() has checked the file's header, descriptor, tables and level index
// before anything here hands it to the transcoder.

#include "ktx2.h"

#include <limits>
#include <mutex>

#include "basisu/transcoder/basisu_transcoder.h"

namespace ktx2 {

namespace {

// what a target is for a file with or without alpha
struct Output {
    basist::transcoder_texture_format basis;
    Format format;
};

Output outputFor(Target target, bool alpha)
{
    switch (target) {
    case Target::Bc7:
        return { basist::transcoder_texture_format::cTFBC7_RGBA, { Codec::Bc7, 4, 4, 16 } };
    case Target::Bc:
        return alpha ? Output{ basist::transcoder_texture_format::cTFBC3_RGBA, { Codec::Bc3, 4, 4, 16 } }
                     : Output{ basist::transcoder_texture_format::cTFBC1_RGB, { Codec::Bc1Rgb, 4, 4, 8 } };
    case Target::Etc2:
        // ETC1 blocks are ETC2 RGB8 blocks
        return alpha ? Output{ basist::transcoder_texture_format::cTFETC2_RGBA, { Codec::Etc2Rgba8, 4, 4, 16 } }
                     : Output{ basist::transcoder_texture_format::cTFETC1_RGB, { Codec::Etc2Rgb8, 4, 4, 8 } };
    case Target::Astc4x4:
        return { basist::transcoder_texture_format::cTFASTC_4x4_RGBA, { Codec::Astc, 4, 4, 16, 0 } };
    case Target::Rgba8:
        break;
    }
    return { basist::transcoder_texture_format::cTFRGBA32, { Codec::Rgba8, 1, 1, 4 } };
}

}

Target basisTarget(const DriverFormats& has, bool gles)
{
    // ETC2 and ASTC on desktop GL are usually unpacked by the driver: RGBA8
    // costs the same memory without the second loss
    constexpr Target desktop[] = { Target::Bc7, Target::Bc };
    constexpr Target es[] = { Target::Astc4x4, Target::Etc2 };
    for (const Target target : gles ? std::span<const Target>(es) : std::span<const Target>(desktop))
        if (targetSupported(has, target))
            return target;
    return Target::Rgba8;
}

bool targetSupported(const DriverFormats& has, Target target)
{
    switch (target) {
    case Target::Bc7:     return has.bptc;
    case Target::Bc:      return has.s3tc;
    case Target::Etc2:    return has.etc2;
    case Target::Astc4x4: return has.astc;
    case Target::Rgba8:   break;
    }
    return true;
}

const char* targetName(Target target)
{
    switch (target) {
    case Target::Bc7:     return "BC7";
    case Target::Bc:      return "BC1/BC3";
    case Target::Etc2:    return "ETC2";
    case Target::Astc4x4: return "ASTC 4x4";
    case Target::Rgba8:   break;
    }
    return "RGBA8";
}

std::optional<Transcoded> transcode(std::span<const uint8_t> file, const Texture& texture, Target target,
                                    std::string& error, bool firstLevelOnly)
{
    const auto fail = [&](std::string why) {
        error = std::move(why);
        return std::nullopt;
    };
    if (!texture.format.isBasis() || texture.levels.empty())
        return fail("not a Basis Universal file");
    if (file.size() > std::numeric_limits<uint32_t>::max())
        return fail("too large for the transcoder");

    // UASTC blocks are read in place (parse checked their offsets): a file
    // whose own start is not aligned is copied to one that is
    std::vector<uint8_t> aligned;
    if (reinterpret_cast<uintptr_t>(file.data()) % 16 != 0) {
        aligned.assign(file.begin(), file.end());
        file = aligned;
    }

    static std::once_flag tablesBuilt;
    std::call_once(tablesBuilt, [] { basist::basisu_transcoder_init(); });

    basist::ktx2_transcoder transcoder;
    if (!transcoder.init(file.data(), uint32_t(file.size())))
        return fail("the transcoder turned down its header");
    // the transcoder must see the file as parse did
    const bool etc1s = texture.format.codec == Codec::Etc1s;
    if (transcoder.is_etc1s() != etc1s || (!etc1s && !transcoder.is_uastc()) ||
        transcoder.get_levels() != texture.levels.size() || transcoder.get_width() != texture.levels[0].width ||
        transcoder.get_height() != texture.levels[0].height || transcoder.get_faces() != 1 ||
        transcoder.get_layers() > 1 || (transcoder.get_has_alpha() != 0) == texture.format.opaque)
        return fail("the transcoder reads its header differently");
    if (!transcoder.start_transcoding())
        return fail("its ETC1S tables are damaged");

    const Output output = outputFor(target, !texture.format.opaque);
    const size_t count = firstLevelOnly ? 1 : texture.levels.size();
    Transcoded out;
    out.texture.format = output.format;
    out.texture.format.opaque = texture.format.opaque;
    size_t total = 0;
    for (size_t i = 0; i < count; ++i)
        total += output.format.levelBytes(texture.levels[i].width, texture.levels[i].height);
    out.bytes.resize(total);

    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const Level& level = texture.levels[i];
        const size_t bytes = output.format.levelBytes(level.width, level.height);
        // blocks, or pixels for RGBA8
        const uint32_t units = uint32_t(bytes / output.format.blockBytes);
        if (!transcoder.transcode_image_level(uint32_t(i), 0, 0, out.bytes.data() + at, units, output.basis))
            return fail("level " + std::to_string(i) + " is damaged");
        out.texture.levels.push_back({ level.width, level.height, { out.bytes.data() + at, bytes } });
        at += bytes;
    }
    return out;
}

Target checkTarget(const Format& format)
{
    // ETC1S to ETC1 is close to a copy of its blocks, as UASTC to ASTC is
    return format.codec == Codec::Etc1s ? Target::Etc2 : Target::Astc4x4;
}

bool canDecodeBase(const Format& format)
{
    return format.isBasis() || canDecode(format);
}

std::span<const uint8_t> basePixels(std::span<const uint8_t> file, const Texture& texture,
                                    std::vector<uint8_t>& scratch)
{
    if (texture.format.codec == Codec::Rgba8)
        return texture.levels[0].data;
    if (texture.format.isBasis()) {
        std::string error;
        auto rgba = transcode(file, texture, Target::Rgba8, error, true);
        if (!rgba)
            return {};
        scratch = std::move(rgba->bytes);
        return scratch;
    }
    auto rgba = decode(texture.format, texture.levels[0]);
    if (!rgba)
        return {};
    scratch = std::move(*rgba);
    return scratch;
}

}
