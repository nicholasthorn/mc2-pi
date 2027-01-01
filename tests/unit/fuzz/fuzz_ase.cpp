// tests/unit/fuzz/fuzz_ase.cpp: a mod's 3D Studio MAX exports: a model
// (mclib/tgl_parse.cpp), and the movement of its nodes from the same text.

#include "fuzz_targets.h"
#include "fuzz_support.h"

#include "ase_peek.h"

#include "utils/mc2log.h"

#include <atomic>
#include <cstdlib>
#include <string_view>

namespace
{

// The reader says why it turns a file down: not thousands of times here.
struct QuietAssets
{
	std::atomic<mc2::log::Level>& level = mc2::log::detail::g_threshold[static_cast<size_t>(mc2::log::Cat::Assets)];
	const mc2::log::Level before = level.exchange(mc2::log::Level::Off);
	~QuietAssets() { level = before; }
};

} // namespace

int fuzzAse(const uint8_t* data, size_t size)
{
	if (size > (1 << 20))
		return 0;
	const QuietAssets quiet;
	fuzzGuarded([&] {
		// not terminated, so that a read past the end is one past the buffer
		const std::string_view text(reinterpret_cast<const char*>(data), size);
		ase_peek::Model model;
		if (!model.ParseASEText(text, "fuzz.ase"))
			return;

		// what drawing goes by, without checking it
		if (model.numTG_TypeShapes <= 0 || model.numTextures < 2)
			abort();
		for (long n = 0; n < model.numTG_TypeShapes; n++)
		{
			if (!model.listOfTypeShapes[n])
				abort();
			const ase_peek::Shape shape(model.listOfTypeShapes[n]);
			for (const TG_TypeTriangle& triangle : shape.triangles)
			{
				if (triangle.localTextureHandle >= static_cast<DWORD>(model.numTextures / 2))
					abort();
				for (const DWORD vertex : triangle.Vertices)
					if (vertex >= shape.vertices.size())
						abort();
			}
		}
		fuzzNoteLoaded();

		ase_peek::Movement movement;
		if (!movement.ParseASEText(text, "fuzz.ase", &model))
			return;
		if (movement.count != model.numTG_TypeShapes || movement.GetNumFrames() <= 0)
			abort();
	});
	return 0;
}
