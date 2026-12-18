#ifndef GLTF_MESH_H
#define GLTF_MESH_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A static model from a binary glTF file (.glb), the format of the Vulkan
// remaster's prop and tree overrides (planning/future-features/KTX2-GLTF.md).
// What a still mesh needs is read; the rest is turned down with a reason or
// left aside. The file comes from a mod: every index, offset and length is
// checked against what the file holds. No GL, SDL or engine heap.
namespace gltf {

// How the file's axes map to the game's shape space (x, y up, z): the
// remaster's two conventions, both turns, so a triangle keeps its winding.
enum class UpAxis : uint8_t {
	legacy,		// the remaster's default for mods: (-x, -y, z), so a model
				// authored from y = -height to 0 stands from 0 to height
	y,			// "upAxis": "y", as Blender writes: (-x, y, -z)
};

struct Vertex {
	std::array<float, 3> position {};
	std::array<float, 3> normal {};		// unit length
	std::array<float, 2> uv {};			// glTF's: v runs down from the image's top, as the engine's
	uint32_t argb = 0xff000000;			// COLOR_0, or black (an ASE model's "no colour")
};

struct Primitive {
	uint32_t texture = 0;			// into Mesh::textures
	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices;	// three a triangle, each below vertices.size()
};

struct Mesh {
	// Game texture names: the base colour image's file name in lower case,
	// with ".tga" for its extension, and "a_" in front when the material is
	// MASK or BLEND (the game's mark for a texture with alpha). "" when a
	// material has no image.
	std::vector<std::string> textures;
	std::vector<Primitive> primitives;
	size_t triangles = 0;
};

// Limits on one model: the flat renderer transforms every vertex of a model
// on the CPU each frame, from pools shared by the whole map.
constexpr size_t kMaxTriangles = 32768;
constexpr size_t kMaxVertices = 65536;

// The model in bytes, a .glb with every node of its scene baked into one
// mesh. std::nullopt with the reason in error for a file this does not read:
// not a .glb version 2, a buffer outside the file, extensions it requires,
// sparse accessors, primitives other than triangles, numbers that are not
// finite, or a model above the limits.
std::optional<Mesh> readGlb(std::span<const uint8_t> bytes, UpAxis axis, std::string& error);

// The game texture name for an image's file name or name (see Mesh::textures).
std::string textureNameFor(std::string_view image, bool alpha);

}

#endif
