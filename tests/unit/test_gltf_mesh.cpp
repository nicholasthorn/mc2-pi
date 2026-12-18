// tests/unit/test_gltf_mesh.cpp: the .glb model reader (mclib/gltf_mesh.h).
// Every file is built here, a few triangles at a time.

#include "doctest.h"

#include "gltf_mesh.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace
{

using Bytes = std::vector<uint8_t>;

void put32(Bytes& out, uint32_t v)
{
	for (int i = 0; i < 4; i++)
		out.push_back(uint8_t(v >> (8 * i)));
}

// A model under construction: binary data, with a view and an accessor for
// each piece, and the JSON that names them.
struct Model
{
	Bytes bin;
	std::string views, accessors;
	int count = 0;

	template <typename T>
	int add(const std::vector<T>& values, int componentType, const char* type, size_t elements, bool normalized = false)
	{
		while (bin.size() % 4)
			bin.push_back(0);
		const size_t offset = bin.size(), bytes = values.size() * sizeof(T);
		bin.resize(offset + bytes);
		std::memcpy(bin.data() + offset, values.data(), bytes);
		if (count)
		{
			views += ",";
			accessors += ",";
		}
		views += "{\"buffer\":0,\"byteOffset\":" + std::to_string(offset) + ",\"byteLength\":" + std::to_string(bytes) + "}";
		accessors += "{\"bufferView\":" + std::to_string(count) + ",\"componentType\":" + std::to_string(componentType)
			+ ",\"type\":\"" + type + "\",\"count\":" + std::to_string(elements)
			+ (normalized ? ",\"normalized\":true" : "") + "}";
		return count++;
	}

	int positions(const std::vector<float>& xyz) { return add(xyz, 5126, "VEC3", xyz.size() / 3); }

	// the whole JSON: the asset, buffer, views and accessors, then rest
	std::string json(const std::string& rest) const
	{
		return "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(bin.size())
			+ "}],\"bufferViews\":[" + views + "],\"accessors\":[" + accessors + "]," + rest + "}";
	}
};

Bytes pack(const std::string& json, const Bytes& bin)
{
	std::string text = json;
	while (text.size() % 4)
		text += ' ';
	Bytes padded = bin;
	while (padded.size() % 4)
		padded.push_back(0);
	Bytes out;
	put32(out, 0x46546C67);
	put32(out, 2);
	put32(out, uint32_t(12 + 8 + text.size() + (padded.empty() ? 0 : 8 + padded.size())));
	put32(out, uint32_t(text.size()));
	put32(out, 0x4E4F534A);
	out.insert(out.end(), text.begin(), text.end());
	if (!padded.empty())
	{
		put32(out, uint32_t(padded.size()));
		put32(out, 0x004E4942);
		out.insert(out.end(), padded.begin(), padded.end());
	}
	return out;
}

const char* kOneMesh = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}]";

std::optional<gltf::Mesh> read(const Bytes& file, gltf::UpAxis axis = gltf::UpAxis::legacy)
{
	std::string error;
	auto mesh = gltf::readGlb(file, axis, error);
	if (!mesh)
		MESSAGE(error);
	return mesh;
}

std::string rejection(const Bytes& file)
{
	std::string error;
	const auto mesh = gltf::readGlb(file, gltf::UpAxis::legacy, error);
	CHECK_FALSE(mesh);
	CHECK_FALSE(error.empty());
	return error;
}

// one triangle in the x-y plane, facing +z
Model triangle()
{
	Model m;
	m.positions({ 0, 0, 0, 1, 0, 0, 0, 1, 0 });
	return m;
}

void checkVec(const std::array<float, 3>& v, float x, float y, float z)
{
	CHECK(v[0] == doctest::Approx(x));
	CHECK(v[1] == doctest::Approx(y));
	CHECK(v[2] == doctest::Approx(z));
}

}

TEST_SUITE("GltfMesh")
{
	TEST_CASE("one triangle, in the remaster's mod axes: x and y turned")
	{
		Model m = triangle();
		const auto mesh = read(pack(m.json(kOneMesh), m.bin));
		REQUIRE(mesh);
		CHECK(mesh->triangles == 1);
		REQUIRE(mesh->primitives.size() == 1);
		const gltf::Primitive& p = mesh->primitives[0];
		REQUIRE(p.vertices.size() == 3);
		CHECK(p.indices == std::vector<uint32_t> { 0, 1, 2 });
		checkVec(p.vertices[1].position, -1, 0, 0);
		checkVec(p.vertices[2].position, 0, -1, 0);
		// no NORMAL: the face's, (0, 0, 1) in the file
		checkVec(p.vertices[0].normal, 0, 0, 1);
		CHECK(p.vertices[0].argb == 0xff000000u);
		CHECK(p.vertices[0].uv[0] == 0.0f);
		// no material: one slot with no texture
		CHECK(mesh->textures == std::vector<std::string> { "" });
		CHECK(p.texture == 0);
	}

	TEST_CASE("\"upAxis\": \"y\" keeps y and turns z")
	{
		Model m = triangle();
		const auto mesh = read(pack(m.json(kOneMesh), m.bin), gltf::UpAxis::y);
		REQUIRE(mesh);
		checkVec(mesh->primitives[0].vertices[1].position, -1, 0, 0);
		checkVec(mesh->primitives[0].vertices[2].position, 0, 1, 0);
		checkVec(mesh->primitives[0].vertices[0].normal, 0, 0, -1);
	}

	TEST_CASE("indices, normals, texture coordinates and colours")
	{
		Model m;
		m.positions({ 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0 });
		m.add(std::vector<float> { 0, 0, 2, 0, 0, 2, 0, 0, 2, 0, 0, 2 }, 5126, "VEC3", 4);	// normals, not unit length
		m.add(std::vector<float> { 0, 0, 1, 0, 0, 1, 0.25f, 0.75f }, 5126, "VEC2", 4);
		m.add(std::vector<uint8_t> { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 51, 102, 153, 0 }, 5121, "VEC4", 4, true);
		m.add(std::vector<uint16_t> { 0, 1, 2, 2, 1, 3 }, 5123, "SCALAR", 6);
		const auto mesh = read(pack(m.json("\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,"
			"\"TEXCOORD_0\":2,\"COLOR_0\":3},\"indices\":4}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}]"), m.bin));
		REQUIRE(mesh);
		CHECK(mesh->triangles == 2);
		const gltf::Primitive& p = mesh->primitives[0];
		CHECK(p.indices == std::vector<uint32_t> { 0, 1, 2, 2, 1, 3 });
		checkVec(p.vertices[3].normal, 0, 0, 1);
		CHECK(p.vertices[3].uv[0] == doctest::Approx(0.25f));
		// glTF's v runs down from the image's top, as the engine's does (tgl.cpp
		// turns 3ds Max's upward v of the stock models): kept as it is
		CHECK(p.vertices[3].uv[1] == doctest::Approx(0.75f));
		CHECK(p.vertices[2].uv[1] == doctest::Approx(1.0f));
		CHECK(p.vertices[0].argb == 0xffff0000u);
		CHECK(p.vertices[1].argb == 0xff00ff00u);
		CHECK(p.vertices[3].argb == 0xff336699u);	// alpha left out
	}

	TEST_CASE("a node's translation, rotation and scale, and its parent's")
	{
		Model m = triangle();
		// parent moves x by 10; child turns 90 degrees about z and doubles
		const auto mesh = read(pack(m.json("\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
			"\"nodes\":[{\"translation\":[10,0,0],\"children\":[1]},{\"mesh\":0,\"rotation\":[0,0,0.70710678,0.70710678],"
			"\"scale\":[2,2,2]}],\"scenes\":[{\"nodes\":[0]}]"), m.bin));
		REQUIRE(mesh);
		const gltf::Primitive& p = mesh->primitives[0];
		// file (1, 0, 0) -> turned (0, 1, 0) -> doubled (0, 2, 0) -> moved (10, 2, 0) -> game (-10, -2, 0)
		checkVec(p.vertices[1].position, -10, -2, 0);
		checkVec(p.vertices[0].position, -10, 0, 0);
		CHECK(p.indices == std::vector<uint32_t> { 0, 1, 2 });
	}

	TEST_CASE("a matrix node, column-major")
	{
		Model m = triangle();
		const auto mesh = read(pack(m.json("\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
			"\"nodes\":[{\"mesh\":0,\"matrix\":[1,0,0,0, 0,1,0,0, 0,0,1,0, 5,6,7,1]}],\"scenes\":[{\"nodes\":[0]}]"), m.bin));
		REQUIRE(mesh);
		checkVec(mesh->primitives[0].vertices[0].position, -5, -6, 7);
	}

	TEST_CASE("a mirroring node keeps the faces the right way out")
	{
		Model m = triangle();
		const auto mesh = read(pack(m.json("\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
			"\"nodes\":[{\"mesh\":0,\"scale\":[-1,1,1]}],\"scenes\":[{\"nodes\":[0]}]"), m.bin));
		REQUIRE(mesh);
		const gltf::Primitive& p = mesh->primitives[0];
		CHECK(p.indices == std::vector<uint32_t> { 0, 2, 1 });
		// the face normal still points out of the face as wound now: +z in the file
		checkVec(p.vertices[0].normal, 0, 0, 1);
	}

	TEST_CASE("with no scene, every node that is no other's child")
	{
		Model m = triangle();
		const auto mesh = read(pack(m.json("\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
			"\"nodes\":[{\"children\":[1]},{\"mesh\":0},{\"mesh\":0,\"translation\":[0,0,1]}]"), m.bin));
		REQUIRE(mesh);
		CHECK(mesh->triangles == 2);
	}

	TEST_CASE("texture names come from the base colour image")
	{
		Model m = triangle();
		const std::string rest = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"material\":0},"
			"{\"attributes\":{\"POSITION\":0},\"material\":1},{\"attributes\":{\"POSITION\":0},\"material\":2},"
			"{\"attributes\":{\"POSITION\":0},\"material\":3}]}],"
			"\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}},"
			"{\"alphaMode\":\"MASK\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":1}}},"
			"{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}},{}],"
			"\"textures\":[{\"source\":0},{\"source\":1}],"
			"\"images\":[{\"uri\":\"Tex/Tower Roof.PNG\"},{\"name\":\"Leaves\",\"bufferView\":0,\"mimeType\":\"image/png\"}],"
			"\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}]";
		const auto mesh = read(pack(m.json(rest), m.bin));
		REQUIRE(mesh);
		CHECK(mesh->textures == std::vector<std::string> { "tower_roof.tga", "a_leaves.tga", "" });
		REQUIRE(mesh->primitives.size() == 4);
		CHECK(mesh->primitives[2].texture == 0);	// the same image: the same slot
		CHECK(mesh->primitives[3].texture == 2);
	}

	TEST_CASE("textureNameFor")
	{
		CHECK(gltf::textureNameFor("roof.png", false) == "roof.tga");
		CHECK(gltf::textureNameFor("C:\\art\\Roof.jpeg", false) == "roof.tga");
		CHECK(gltf::textureNameFor("a_leaf.png", true) == "a_leaf.tga");
		CHECK(gltf::textureNameFor("leaf", true) == "a_leaf.tga");
		CHECK(gltf::textureNameFor("my tex!.png", false) == "my_tex_.tga");
		CHECK(gltf::textureNameFor(".png", false) == "_png.tga");
		CHECK(gltf::textureNameFor("dir/", false) == "");
		CHECK(gltf::textureNameFor("", false) == "");
		CHECK(gltf::textureNameFor(std::string(300, 'x'), false).size() == 204);
	}

	TEST_CASE("files that are not a .glb this reads")
	{
		Model m = triangle();
		const Bytes good = pack(m.json(kOneMesh), m.bin);
		REQUIRE(read(good));

		Bytes bad = good;
		bad[0] = 'X';
		CHECK(rejection(bad) == "not a .glb file");
		bad = good;
		bad[4] = 1;
		CHECK(rejection(bad) == "not a version 2 .glb");
		bad = good;
		bad[8] += 4;
		CHECK(rejection(bad) == "its length is not the file's");
		bad = good;
		bad[16] = 'X';
		CHECK(rejection(bad) == "no JSON chunk");
		CHECK(rejection(Bytes(good.begin(), good.begin() + 19)) == "not a .glb file");
		CHECK(rejection(pack("[1]", m.bin)).find("not an object") != std::string::npos);
		CHECK(rejection(pack("{", m.bin)).find("its JSON") == 0);
	}

	TEST_CASE("what is turned down, and why")
	{
		Model m = triangle();
		auto with = [&](const std::string& from, const std::string& to) {
			std::string json = m.json(kOneMesh);
			const size_t at = json.find(from);
			REQUIRE(at != std::string::npos);
			json.replace(at, from.size(), to);
			return rejection(pack(json, m.bin));
		};
		CHECK(with("\"2.0\"", "\"1.0\"").find("not glTF 2") == 0);
		CHECK(with("\"asset\"", "\"extensionsRequired\":[\"KHR_draco_mesh_compression\"],\"asset\"")
			== "needs extension KHR_draco_mesh_compression");
		CHECK(with("{\"byteLength\"", "{\"uri\":\"model.bin\",\"byteLength\"").find("separate file") != std::string::npos);
		CHECK(with("\"byteLength\":36}]", "\"byteLength\":40}]").find("longer than") != std::string::npos);
		CHECK(with("\"byteOffset\":0,\"byteLength\":36}", "\"byteOffset\":4,\"byteLength\":36}").find("outside") != std::string::npos);
		CHECK(with("\"count\":3", "\"count\":4").find("runs past") != std::string::npos);
		CHECK(with("\"count\":3", "\"count\":3,\"byteOffset\":4").find("runs past") != std::string::npos);
		CHECK(with("\"byteOffset\":0,\"byteLength\":36}", "\"byteOffset\":0,\"byteLength\":36,\"byteStride\":8}").find("stride")
			!= std::string::npos);
		CHECK(with("\"count\":3", "\"count\":3,\"sparse\":{}").find("sparse") != std::string::npos);
		CHECK(with("\"componentType\":5126", "\"componentType\":5121").find("three floats") != std::string::npos);
		CHECK(with("\"POSITION\":0}", "\"POSITION\":0},\"mode\":1").find("not triangles") != std::string::npos);
		CHECK(with("\"POSITION\":0", "\"POSITION\":7").find("missing") != std::string::npos);
		CHECK(with("\"nodes\":[{\"mesh\":0}]", "\"nodes\":[{\"mesh\":0,\"children\":[0]}]").find("twice") != std::string::npos);
		CHECK(with("\"nodes\":[{\"mesh\":0}]", "\"nodes\":[{\"mesh\":3}]").find("no mesh") != std::string::npos);
		CHECK(with("\"nodes\":[{\"mesh\":0}]", "\"nodes\":[{\"mesh\":0,\"scale\":[1,2]}]").find("scale") != std::string::npos);
		CHECK(with("\"nodes\":[{\"mesh\":0}]", "\"nodes\":[{\"mesh\":0,\"scale\":[1,1e300,1]}]").find("scale") != std::string::npos);
		CHECK(with("\"scenes\":[{\"nodes\":[0]}]", "\"scenes\":[{\"nodes\":[0]}],\"scene\":2").find("no scene") == 0);
		CHECK(with("\"nodes\":[{\"mesh\":0}]", "\"nodes\":[{}]") == "no triangles");
	}

	TEST_CASE("indices must name vertices, three a triangle")
	{
		Model m = triangle();
		m.add(std::vector<uint16_t> { 0, 1, 3, 0 }, 5123, "SCALAR", 3);
		const std::string rest = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
			"\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}]";
		CHECK(rejection(pack(m.json(rest), m.bin)) == "an index is past the vertices");

		Model two = triangle();
		two.add(std::vector<uint16_t> { 0, 1 }, 5123, "SCALAR", 2);
		CHECK(rejection(pack(two.json(rest), two.bin)) == "an index count is not a multiple of three");

		Model floats = triangle();
		floats.add(std::vector<float> { 0, 1, 2 }, 5126, "SCALAR", 3);
		CHECK(rejection(pack(floats.json(rest), floats.bin)) == "indices are not unsigned integers");
	}

	TEST_CASE("positions must be finite")
	{
		Model m;
		m.positions({ 0, 0, 0, 1, 0, 0, 0, std::numeric_limits<float>::quiet_NaN(), 0 });
		CHECK(rejection(pack(m.json(kOneMesh), m.bin)) == "a position is not a finite number");
	}

	TEST_CASE("a model above the limit is turned down")
	{
		Model m = triangle();
		m.add(std::vector<uint16_t>((gltf::kMaxTriangles + 1) * 3, 0), 5123, "SCALAR", (gltf::kMaxTriangles + 1) * 3);
		const std::string rest = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
			"\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}]";
		CHECK(rejection(pack(m.json(rest), m.bin)).find("more than") != std::string::npos);

		// the same primitive in two nodes counts twice
		Model half = triangle();
		half.add(std::vector<uint16_t>(gltf::kMaxTriangles * 3 / 2 + 3, 0), 5123, "SCALAR", gltf::kMaxTriangles * 3 / 2 + 3);
		const std::string twice = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
			"\"nodes\":[{\"mesh\":0},{\"mesh\":0}],\"scenes\":[{\"nodes\":[0,1]}]";
		CHECK(rejection(pack(half.json(twice), half.bin)) == "more than 32768 triangles");
	}

	TEST_CASE("a file cut short anywhere is turned down, never read past")
	{
		Model m;
		m.positions({ 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0 });
		m.add(std::vector<float> { 0, 0, 1, 0, 0, 1, 0.25f, 0.75f }, 5126, "VEC2", 4);
		m.add(std::vector<uint8_t> { 0, 1, 2, 2, 1, 3 }, 5121, "SCALAR", 6);
		const Bytes good = pack(m.json("\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":1},"
			"\"indices\":2}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}]"), m.bin);
		REQUIRE(read(good));
		for (size_t cut = 0; cut < good.size(); cut++)
		{
			Bytes part(good.begin(), good.begin() + cut);
			// with the length field saying so, or the file's full length
			std::string error;
			CHECK_FALSE(gltf::readGlb(part, gltf::UpAxis::legacy, error));
			if (cut >= 12)
			{
				part[8] = uint8_t(cut);
				part[9] = uint8_t(cut >> 8);
				part[10] = part[11] = 0;
				CHECK_FALSE(gltf::readGlb(part, gltf::UpAxis::legacy, error));
			}
		}
	}
}
