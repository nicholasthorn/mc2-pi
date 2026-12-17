// tests/unit/fuzz/fuzz_ktx2.cpp: the KTX2 texture reader over any bytes, and
// the decoder over every level it accepts.

#include "fuzz_targets.h"
#include "fuzz_support.h"

#include "utils/ktx2.h"

#include <cstdlib>
#include <string>

int fuzzKtx2(const uint8_t* data, size_t size)
{
	if (size > (1 << 20))
		return 0;
	fuzzGuarded([&] {
		std::string error;
		const std::optional<ktx2::Texture> texture = ktx2::parse({ data, size }, error);
		if (!texture)
			return;
		for (const ktx2::Level& level : texture->levels)
		{
			// what parse accepted must decode, whole
			const auto rgba = ktx2::decode(texture->format, level);
			if (rgba.has_value() != ktx2::canDecode(texture->format))
				abort();
			if (rgba && rgba->size() != size_t(level.width) * level.height * 4)
				abort();
			// read each level to its end, as the upload does: ASan sees a bad span
			volatile uint8_t sink = 0;
			for (const uint8_t byte : level.data)
				sink = byte;
			(void)sink;
		}
		fuzzNoteLoaded();
	});
	return 0;
}
