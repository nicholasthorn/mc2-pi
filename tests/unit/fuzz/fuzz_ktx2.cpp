// tests/unit/fuzz/fuzz_ktx2.cpp: the KTX2 texture reader over any bytes, the
// decoder over every level it accepts, and the Basis Universal transcoder over
// every Basis file it accepts.

#include "fuzz_targets.h"
#include "fuzz_support.h"

#include "utils/ktx2.h"

#include <cstdlib>
#include <string>

namespace {

// read each level to its end, as the upload does: ASan sees a bad span
void touch(const ktx2::Level& level)
{
	volatile uint8_t sink = 0;
	for (const uint8_t byte : level.data)
		sink = byte;
	(void)sink;
}

}

int fuzzKtx2(const uint8_t* data, size_t size)
{
	if (size > (1 << 20))
		return 0;
	fuzzGuarded([&] {
		std::string error;
		const std::optional<ktx2::Texture> texture = ktx2::parse({ data, size }, error);
		if (!texture)
			return;
		if (texture->format.isBasis())
		{
			// one target per input, picked by its last byte, so each is reached
			// without transcoding every input five times
			const auto target = ktx2::Target(data[size - 1] % 5);
			const auto out = ktx2::transcode({ data, size }, *texture, target, error);
			if (!out)
				return;
			if (out->texture.levels.size() != texture->levels.size() || out->texture.format.isBasis())
				abort();
			for (const ktx2::Level& level : out->texture.levels)
			{
				if (level.data.size() != out->texture.format.levelBytes(level.width, level.height))
					abort();
				touch(level);
			}
			fuzzNoteLoaded();
			return;
		}
		for (const ktx2::Level& level : texture->levels)
		{
			// what parse accepted must decode, whole
			const auto rgba = ktx2::decode(texture->format, level);
			if (rgba.has_value() != ktx2::canDecode(texture->format))
				abort();
			if (rgba && rgba->size() != size_t(level.width) * level.height * 4)
				abort();
			touch(level);
		}
		fuzzNoteLoaded();
	});
	return 0;
}
