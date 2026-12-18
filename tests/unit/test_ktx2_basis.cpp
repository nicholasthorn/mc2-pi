// tests/unit/test_ktx2_basis.cpp: Basis Universal KTX2 files (ETC1S and
// UASTC), read by the KTX2 reader and transcoded by Binomial's transcoder
// (GameOS/gameos/utils/ktx2_basis.cpp). The files are the fuzz seeds made by
// fuzz/make_ktx2_basis_seeds.py, from pictures drawn there and below.

#include "doctest.h"

#include "utils/ktx2.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace
{

using Bytes = std::vector<uint8_t>;

Bytes seed(const char* name)
{
	Bytes out;
	const std::string path = std::string(MC2_TEST_FIXTURE_DIR) + "/fuzz_corpus/ktx2/" + name + ".ktx2";
	FILE* f = fopen(path.c_str(), "rb");
	REQUIRE_MESSAGE(f != nullptr, "missing seed ", path);
	uint8_t buffer[4096];
	size_t n;
	while ((n = fread(buffer, 1, sizeof(buffer), f)) > 0)
		out.insert(out.end(), buffer, buffer + n);
	fclose(f);
	return out;
}

ktx2::Texture parsed(const Bytes& file)
{
	std::string error;
	const std::optional<ktx2::Texture> texture = ktx2::parse(file, error);
	REQUIRE_MESSAGE(texture.has_value(), error);
	return *texture;
}

std::string reason(const Bytes& file)
{
	std::string error;
	const std::optional<ktx2::Texture> texture = ktx2::parse(file, error);
	CHECK(texture.has_value() == error.empty());
	if (texture)
		CHECK_FALSE(texture->levels.empty());
	return error;
}

ktx2::Transcoded transcoded(const Bytes& file, ktx2::Target target)
{
	std::string error;
	std::optional<ktx2::Transcoded> out = ktx2::transcode(file, parsed(file), target, error);
	REQUIRE_MESSAGE(out.has_value(), error);
	return std::move(*out);
}

// the seed script's picture: a colour ramp, a checker of 4-pixel squares and,
// with alpha, a ramp in alpha
Bytes picture(uint32_t width, uint32_t height, bool alpha)
{
	Bytes out;
	for (uint32_t y = 0; y < height; y++)
		for (uint32_t x = 0; x < width; x++)
		{
			out.push_back(uint8_t(x * 255 / std::max(width - 1, 1u)));
			out.push_back(uint8_t(y * 255 / std::max(height - 1, 1u)));
			out.push_back((x / 4 + y / 4) % 2 ? 255 : 0);
			out.push_back(alpha ? uint8_t((x + y) * 255 / std::max(width + height - 2, 1u)) : 255);
		}
	return out;
}

// the mean difference of two RGBA8 pictures, per channel
double meanError(const Bytes& a, std::span<const uint8_t> b)
{
	REQUIRE(a.size() == b.size());
	double sum = 0;
	for (size_t i = 0; i < a.size(); i++)
		sum += std::abs(int(a[i]) - int(b[i]));
	return sum / double(a.size());
}

void set32(Bytes& file, size_t at, uint32_t value)
{
	for (int i = 0; i < 4; i++)
		file[at + i] = uint8_t(value >> (8 * i));
}

uint32_t get32(const Bytes& file, size_t at)
{
	return uint32_t(file[at]) | uint32_t(file[at + 1]) << 8 | uint32_t(file[at + 2]) << 16 |
		uint32_t(file[at + 3]) << 24;
}

struct Seed
{
	const char* name;
	ktx2::Codec codec;
	uint32_t width, height;
	bool alpha;
	size_t levels;
	double maxError;    // ETC1S is coarse; UASTC close to the picture
};

const Seed kSeeds[] = {
	{ "basis-etc1s-rgb", ktx2::Codec::Etc1s, 16, 16, false, 5, 16.0 },
	{ "basis-etc1s-rgba", ktx2::Codec::Etc1s, 12, 8, true, 1, 16.0 },
	{ "basis-uastc-rgb", ktx2::Codec::Uastc, 8, 8, false, 1, 4.0 },
	{ "basis-uastc-rgba-zstd", ktx2::Codec::Uastc, 16, 8, true, 5, 4.0 },
};

const ktx2::Target kTargets[] = { ktx2::Target::Rgba8, ktx2::Target::Bc, ktx2::Target::Bc7, ktx2::Target::Etc2,
	ktx2::Target::Astc4x4 };

} // namespace

TEST_SUITE("Ktx2Basis")
{

TEST_CASE("the target is the best format the driver samples")
{
	using T = ktx2::Target;
	ktx2::DriverFormats pc;
	pc.s3tc = pc.bptc = pc.etc2 = true;
	CHECK(ktx2::basisTarget(pc, false) == T::Bc7);
	pc.bptc = false;
	CHECK(ktx2::basisTarget(pc, false) == T::Bc);
	// desktop drivers usually unpack ETC2 and ASTC: RGBA8 is no worse
	pc.s3tc = false;
	pc.astc = true;
	CHECK(ktx2::basisTarget(pc, false) == T::Rgba8);

	ktx2::DriverFormats quest;
	quest.etc2 = quest.astc = true;
	CHECK(ktx2::basisTarget(quest, true) == T::Astc4x4);
	quest.s3tc = quest.bptc = true;         // a GLES driver with BC too still takes ASTC
	CHECK(ktx2::basisTarget(quest, true) == T::Astc4x4);
	ktx2::DriverFormats pi;
	pi.etc2 = true;
	CHECK(ktx2::basisTarget(pi, true) == T::Etc2);
	CHECK(ktx2::basisTarget(ktx2::DriverFormats{}, true) == T::Rgba8);
	CHECK(ktx2::basisTarget(ktx2::DriverFormats{}, false) == T::Rgba8);

	CHECK(ktx2::targetSupported(ktx2::DriverFormats{}, T::Rgba8));
	CHECK_FALSE(ktx2::targetSupported(pi, T::Astc4x4));
	CHECK(ktx2::targetSupported(pi, T::Etc2));
	CHECK(ktx2::targetSupported(pc, T::Astc4x4));
	CHECK_FALSE(ktx2::targetSupported(pc, T::Bc7));
}

TEST_CASE("ETC1S and UASTC files read as Basis, with or without alpha")
{
	for (const Seed& s : kSeeds)
	{
		CAPTURE(std::string(s.name));
		const Bytes file = seed(s.name);
		const ktx2::Texture texture = parsed(file);
		CHECK(texture.format.codec == s.codec);
		CHECK(texture.format.isBasis());
		CHECK(texture.format.hasAlpha() == s.alpha);
		CHECK(texture.levels.size() == s.levels);
		CHECK(texture.levels[0].width == s.width);
		CHECK(texture.levels[0].height == s.height);
		CHECK_FALSE(ktx2::canDecode(texture.format));
	}
}

TEST_CASE("every target transcodes every level, at the size its format needs")
{
	for (const Seed& s : kSeeds)
		for (const ktx2::Target target : kTargets)
		{
			CAPTURE(std::string(s.name));
			CAPTURE(std::string(ktx2::targetName(target)));
			const Bytes file = seed(s.name);
			const ktx2::Transcoded out = transcoded(file, target);
			const ktx2::Format& format = out.texture.format;
			CHECK_FALSE(format.isBasis());
			CHECK(format.hasAlpha() == s.alpha);
			REQUIRE(out.texture.levels.size() == s.levels);
			size_t total = 0;
			for (const ktx2::Level& level : out.texture.levels)
			{
				CHECK(level.data.size() == format.levelBytes(level.width, level.height));
				CHECK(level.data.data() >= out.bytes.data());
				CHECK(level.data.data() + level.data.size() <= out.bytes.data() + out.bytes.size());
				total += level.data.size();
			}
			CHECK(total == out.bytes.size());
			// the variant with alpha only for a file with alpha
			if (target == ktx2::Target::Bc)
				CHECK(format.codec == (s.alpha ? ktx2::Codec::Bc3 : ktx2::Codec::Bc1Rgb));
			if (target == ktx2::Target::Etc2)
				CHECK(format.codec == (s.alpha ? ktx2::Codec::Etc2Rgba8 : ktx2::Codec::Etc2Rgb8));
			if (target == ktx2::Target::Astc4x4)
				CHECK((format.codec == ktx2::Codec::Astc && format.astcSize == 0));
		}
}

TEST_CASE("the pixels match the picture the file was made from")
{
	for (const Seed& s : kSeeds)
	{
		CAPTURE(std::string(s.name));
		const Bytes file = seed(s.name);
		const ktx2::Transcoded rgba = transcoded(file, ktx2::Target::Rgba8);
		const double error = meanError(picture(s.width, s.height, s.alpha), rgba.texture.levels[0].data);
		CHECK_MESSAGE(error < s.maxError, "mean error ", error);
		// BC7, BC1 and BC3 decode (bcdec) to near the transcoder's own RGBA8.
		// Not close: the picture's blocks change in two directions, which a
		// BC1 or BC7 mode 5 block (one line of colours) cannot follow. The
		// ETC1S seed's BC7 blocks decode to exactly what basisu's own decoder
		// gives (basisu -unpack), so the loss is the transcoder's.
		for (const ktx2::Target target : { ktx2::Target::Bc7, ktx2::Target::Bc })
		{
			CAPTURE(std::string(ktx2::targetName(target)));
			const ktx2::Transcoded bc = transcoded(file, target);
			const std::optional<Bytes> decoded = ktx2::decode(bc.texture.format, bc.texture.levels[0]);
			REQUIRE(decoded);
			const double apart = meanError(*decoded, rgba.texture.levels[0].data);
			CHECK_MESSAGE(apart < 32.0, "mean difference ", apart);
			// UASTC to BC7 is nearly exact
			if (s.codec == ktx2::Codec::Uastc && target == ktx2::Target::Bc7)
				CHECK_MESSAGE(apart < 1.0, "mean difference ", apart);
		}
	}
}

TEST_CASE("the first level alone, for reading a texture's pixels")
{
	const Bytes file = seed("basis-uastc-rgba-zstd");
	std::string error;
	const auto out = ktx2::transcode(file, parsed(file), ktx2::Target::Rgba8, error, true);
	REQUIRE(out);
	REQUIRE(out->texture.levels.size() == 1);
	CHECK(out->bytes.size() == 16 * 8 * 4);
}

TEST_CASE("the first level as RGBA8, whatever the file holds")
{
	for (const char* name : { "basis-etc1s-rgba", "basis-uastc-rgba-zstd" })
	{
		CAPTURE(name);
		const Bytes file = seed(name);
		const ktx2::Texture texture = parsed(file);
		CHECK(ktx2::canDecodeBase(texture.format));
		std::vector<uint8_t> scratch;
		const std::span<const uint8_t> pixels = ktx2::basePixels(file, texture, scratch);
		const ktx2::Level& base = texture.levels[0];
		REQUIRE(pixels.size() == size_t(base.width) * base.height * 4);
		const ktx2::Transcoded rgba = transcoded(file, ktx2::Target::Rgba8);
		CHECK(std::equal(pixels.begin(), pixels.end(), rgba.texture.levels[0].data.begin()));
	}
}

TEST_CASE("a file is checked against the cheapest target for its codec")
{
	for (const char* name : { "basis-etc1s-rgb", "basis-etc1s-rgba", "basis-uastc-rgb", "basis-uastc-rgba-zstd" })
	{
		CAPTURE(name);
		const Bytes file = seed(name);
		const ktx2::Texture texture = parsed(file);
		const ktx2::Target target = ktx2::checkTarget(texture.format);
		CHECK(target == (texture.format.codec == ktx2::Codec::Etc1s ? ktx2::Target::Etc2 : ktx2::Target::Astc4x4));
		transcoded(file, target);
	}
}

TEST_CASE("a damaged Basis file is turned down by the reader")
{
	CHECK(reason(seed("bad-basis-etc1s-slice")).find("ETC1S slices") != std::string::npos);

	const Bytes etc1s = seed("basis-etc1s-rgba");
	const Bytes uastc = seed("basis-uastc-rgb");
	const size_t dfd = get32(etc1s, 48);
	const auto changed = [](Bytes file, auto change) {
		change(file);
		return reason(file);
	};
	CHECK(changed(etc1s, [](Bytes&) {}) == "");
	CHECK(changed(etc1s, [&](Bytes& f) { f[dfd + 12] = 167; }).find("colour model 167") != std::string::npos);
	CHECK(changed(etc1s, [&](Bytes& f) { f[dfd + 14] = 0; }).find("transfer function") == 0);
	CHECK(changed(etc1s, [&](Bytes& f) { set32(f, dfd, 61); }).find("descriptor") != std::string::npos);
	CHECK(changed(etc1s, [&](Bytes& f) { set32(f, 52, 0x7fffffff); }).find("descriptor") != std::string::npos);
	CHECK(changed(etc1s, [](Bytes& f) { set32(f, 44, 0); }) == "ETC1S without BasisLZ supercompression");
	CHECK(changed(etc1s, [](Bytes& f) { set32(f, 72, 19); }).find("ETC1S tables") != std::string::npos);
	CHECK(changed(etc1s, [](Bytes& f) { set32(f, 68, 1); }).find("ETC1S tables") != std::string::npos);
	// an ETC1S level states no unpacked length
	CHECK(changed(etc1s, [](Bytes& f) { set32(f, 80 + 16, 1); }) == "level 0 has the wrong length");

	CHECK(changed(uastc, [](Bytes&) {}) == "");
	CHECK(changed(uastc, [](Bytes& f) { set32(f, 44, 1); }) == "UASTC with supercompression 1");
	CHECK(changed(uastc, [](Bytes& f) { set32(f, 72, 4); }).find("global data") != std::string::npos);
	CHECK(changed(uastc, [](Bytes& f) { set32(f, 80 + 8, 64 + 16); }) == "level 0 has the wrong length");
	// HDR is not read
	CHECK(changed(uastc, [](Bytes& f) { f[get32(f, 48) + 12] = 167; }).find("no HDR") != std::string::npos);
	// UASTC blocks are read in place: a level one byte along, moved there whole
	CHECK(changed(uastc, [](Bytes& f) {
		const size_t at = get32(f, 80), length = get32(f, 80 + 8);
		f.insert(f.begin() + long(at), 0);
		set32(f, 80, uint32_t(at + 1));
		REQUIRE(at + 1 + length == f.size());
	}) == "level 0 is not aligned to its 16-byte blocks");
	CHECK(reason(seed("bad-basis-uastc-misaligned")) != "");
}

TEST_CASE("a file that does not start on an aligned address is transcoded from a copy")
{
	for (const char* name : { "basis-uastc-rgb", "basis-etc1s-rgba" })
	{
		CAPTURE(name);
		const Bytes file = seed(name);
		Bytes shifted(file.size() + 1);
		std::copy(file.begin(), file.end(), shifted.begin() + 1);
		const std::span<const uint8_t> odd(shifted.data() + 1, file.size());
		std::string error;
		const std::optional<ktx2::Texture> texture = ktx2::parse(odd, error);
		REQUIRE_MESSAGE(texture, error);
		const auto out = ktx2::transcode(odd, *texture, ktx2::Target::Rgba8, error);
		REQUIRE_MESSAGE(out, error);
		CHECK(out->bytes == transcoded(file, ktx2::Target::Rgba8).bytes);
	}
}

TEST_CASE("a Basis file cut short anywhere is turned down, not read past")
{
	for (const Seed& s : kSeeds)
	{
		CAPTURE(std::string(s.name));
		const Bytes file = seed(s.name);
		for (size_t size = 0; size < file.size(); size++)
		{
			const Bytes cut(file.begin(), file.begin() + size);
			std::string error;
			const std::optional<ktx2::Texture> texture = ktx2::parse(cut, error);
			// the end of a file may be padding, so a shorter one can still read:
			// then it must transcode or be turned down there
			if (texture)
				(void)ktx2::transcode(cut, *texture, ktx2::Target::Rgba8, error);
		}
	}
}

TEST_CASE("a file that is not Basis is not transcoded")
{
	Bytes plain = seed("rgba8-srgb");
	std::string error;
	CHECK_FALSE(ktx2::transcode(plain, parsed(plain), ktx2::Target::Rgba8, error));
	CHECK(error == "not a Basis Universal file");
	// its pixels are the stored bytes, with no copy
	const ktx2::Texture texture = parsed(plain);
	std::vector<uint8_t> scratch;
	CHECK(ktx2::basePixels(plain, texture, scratch).data() == texture.levels[0].data.data());
	CHECK(scratch.empty());
}

}
