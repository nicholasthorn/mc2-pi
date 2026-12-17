// tests/unit/fuzz/fuzz_gltf.cpp: a mod's models: the .glb reader, and the
// models.json reader that names them (JSON through both).

#include "fuzz_targets.h"
#include "fuzz_support.h"

#include "gltf_mesh.h"
#include "model_overrides.h"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{

bool finite(const std::array<float, 3>& v)
{
	return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

}

int fuzzGltf(const uint8_t* data, size_t size)
{
	if (size > (1 << 20))
		return 0;
	fuzzGuarded([&] {
		bool loaded = false;
		for (const gltf::UpAxis axis : { gltf::UpAxis::legacy, gltf::UpAxis::y })
		{
			std::string error;
			const std::optional<gltf::Mesh> mesh = gltf::readGlb({ data, size }, axis, error);
			if (!mesh)
			{
				if (error.empty())
					abort();
				continue;
			}
			// what the engine's shapes are built on (model_override_shape.cpp)
			size_t triangles = 0;
			for (const gltf::Primitive& p : mesh->primitives)
			{
				if (p.indices.size() % 3 != 0 || p.texture >= mesh->textures.size())
					abort();
				for (const uint32_t i : p.indices)
					if (i >= p.vertices.size())
						abort();
				for (const gltf::Vertex& v : p.vertices)
					if (!finite(v.position) || !finite(v.normal) || !std::isfinite(v.uv[0]) || !std::isfinite(v.uv[1]))
						abort();
				triangles += p.indices.size() / 3;
			}
			if (triangles != mesh->triangles || triangles == 0 || triangles > gltf::kMaxTriangles)
				abort();
			loaded = true;
		}
		if (loaded)
			fuzzNoteLoaded();
	});
	return 0;
}

int fuzzModelsJson(const uint8_t* data, size_t size)
{
	if (size > (1 << 20))
		return 0;
	fuzzGuarded([&] {
		std::vector<model_overrides::Record> records;
		std::vector<std::string> notes;
		model_overrides::parse(std::string_view(reinterpret_cast<const char*>(data), size), "mods/fuzz/data/model_overrides",
			records, notes);
		const std::string dir = "mods/fuzz/data/model_overrides/";
		for (const model_overrides::Record& r : records)
		{
			// a kept record names a .glb inside the folder
			if (r.source.compare(0, dir.size(), dir) != 0 || r.source.find("/../") != std::string::npos
				|| r.source.find("//") != std::string::npos
				|| (!r.destroyed.empty() && r.destroyed.compare(0, dir.size(), dir) != 0))
				abort();
			if (!model_overrides::find(records, r.cls, r.name))
				abort();
		}
		if (!records.empty())
			fuzzNoteLoaded();
	});
	return 0;
}
