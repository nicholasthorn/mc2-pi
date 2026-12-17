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
		std::string error;
		const std::optional<ktx2::Texture> texture = ktx2::parse({ data, size }, error);
		if (!texture)
			return;
		for (const ktx2::Level& level : texture->levels)
		{
			if (ktx2::decode(texture->format, level).has_value() != ktx2::canDecode(texture->format))
				return;
			// read each level whole, as the upload does: ASan sees a bad span
			const std::vector<uint8_t> copy(level.data.begin(), level.data.end());
			if (copy.size() != level.data.size())
				return;
		}
		fuzzNoteLoaded();
	});
	return 0;
}
