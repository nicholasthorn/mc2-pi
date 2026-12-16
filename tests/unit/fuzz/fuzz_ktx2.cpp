// tests/unit/fuzz/fuzz_ktx2.cpp: the KTX2 texture reader over any bytes, and
// the decoder over every level it accepts.

#include "fuzz_targets.h"
#include "fuzz_support.h"

#include "utils/ktx2.h"

#include <string>
#include <vector>

int fuzzKtx2(const uint8_t* data, size_t size)
{
	if (size > (1 << 20))
		return 0;
	fuzzGuarded([&] {
		ktx2::Texture texture;
		std::string error;
		if (!ktx2::parse({ data, size }, texture, error))
			return;
		for (const ktx2::Level& level : texture.levels)
		{
			std::vector<uint8_t> rgba;
			if (ktx2::decode(texture.format, level, rgba) != ktx2::canDecode(texture.format))
				return;
			// read each level whole, as the upload does: ASan sees a bad span
			rgba.assign(level.data.begin(), level.data.end());
		}
		fuzzNoteLoaded();
	});
	return 0;
}
