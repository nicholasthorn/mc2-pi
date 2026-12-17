#include "gltf_mesh.h"

#include "json_value.h"
#include "math/glm_config.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

// Written from the Khronos glTF 2.0 specification
// (https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html), sections 3.6
// (accessors), 3.7 (meshes), 3.5 (nodes) and 4.4 (the GLB container).

namespace gltf {

namespace {

constexpr uint32_t kMagic = 0x46546C67;		// "glTF"
constexpr uint32_t kChunkJson = 0x4E4F534A;	// "JSON"
constexpr uint32_t kChunkBin = 0x004E4942;	// "BIN\0"
constexpr int kMaxNodeDepth = 64;

uint32_t le32(const uint8_t* p)
{
	return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// One accessor, checked: element i, component c is at base + i * stride
// + c * componentSize, all inside the binary chunk.
struct Accessor {
	const uint8_t* base = nullptr;
	size_t stride = 0;
	size_t count = 0;
	uint32_t componentType = 0;
	size_t components = 0;
	bool normalized = false;

	float get(size_t i, size_t c) const
	{
		const uint8_t* p = base + i * stride;
		switch (componentType) {
		case 5126: {
			float f;
			std::memcpy(&f, p + c * 4, 4);
			return f;
		}
		case 5121: return normalized ? p[c] / 255.0f : float(p[c]);
		case 5120: {
			const float v = float(int8_t(p[c]));
			return normalized ? std::max(v / 127.0f, -1.0f) : v;
		}
		case 5123: {
			uint16_t v;
			std::memcpy(&v, p + c * 2, 2);
			return normalized ? v / 65535.0f : float(v);
		}
		case 5122: {
			int16_t v;
			std::memcpy(&v, p + c * 2, 2);
			return normalized ? std::max(v / 32767.0f, -1.0f) : float(v);
		}
		default: return 0.0f;
		}
	}

	uint32_t getIndex(size_t i) const
	{
		const uint8_t* p = base + i * stride;
		switch (componentType) {
		case 5121: return p[0];
		case 5123: {
			uint16_t v;
			std::memcpy(&v, p, 2);
			return v;
		}
		default: return le32(p);
		}
	}
};

size_t componentSize(uint32_t type)
{
	switch (type) {
	case 5120: case 5121: return 1;
	case 5122: case 5123: return 2;
	case 5125: case 5126: return 4;
	default: return 0;
	}
}

size_t componentCount(std::string_view type)
{
	if (type == "SCALAR") return 1;
	if (type == "VEC2") return 2;
	if (type == "VEC3") return 3;
	if (type == "VEC4") return 4;
	return 0;
}

class Reader {
public:
	Reader(const json::Value& doc, std::span<const uint8_t> bin, UpAxis axis, std::string& error)
		: doc_(doc), bin_(bin), axis_(axis), error_(error)
	{
	}

	std::optional<Mesh> read()
	{
		const std::string& version = doc_["asset"]["version"].string();
		if (version.compare(0, 2, "2.") != 0)
			return fail("not glTF 2 (asset.version \"" + version + "\")");
		const json::Value& required = doc_["extensionsRequired"];
		if (required.size() > 0)
			return fail("needs extension " + required[size_t(0)].string());
		if (!bufferLength())
			return std::nullopt;

		const json::Value& nodes = doc_["nodes"];
		used_.assign(nodes.size(), false);
		std::vector<uint32_t> roots;
		if (doc_.has("scenes")) {
			const std::optional<uint32_t> scene = doc_.has("scene") ? doc_["scene"].index() : std::optional<uint32_t>(0);
			if (!scene || *scene >= doc_["scenes"].size())
				return fail("no scene " + std::to_string(scene.value_or(0)));
			for (const json::Value& n : doc_["scenes"][*scene]["nodes"].items()) {
				const std::optional<uint32_t> i = n.index();
				if (!i)
					return fail("a scene's node is not an index");
				roots.push_back(*i);
			}
		} else {
			// no scene: every node that is no other node's child
			std::vector<bool> child(nodes.size(), false);
			for (const json::Value& node : nodes.items())
				for (const json::Value& c : node["children"].items())
					if (const std::optional<uint32_t> i = c.index(); i && *i < child.size())
						child[*i] = true;
			for (uint32_t i = 0; i < child.size(); ++i)
				if (!child[i])
					roots.push_back(i);
		}
		for (uint32_t root : roots)
			if (!node(root, glm::mat4(1.0f), 0))
				return std::nullopt;
		if (mesh_.triangles == 0)
			return fail("no triangles");
		return std::move(mesh_);
	}

private:
	std::nullopt_t fail(std::string_view why)
	{
		if (error_.empty())
			error_.assign(why);
		return std::nullopt;
	}

	bool bad(std::string_view why)
	{
		fail(why);
		return false;
	}

	// The one buffer a .glb's views may use: buffer 0, its binary chunk.
	bool bufferLength()
	{
		const json::Value& buffers = doc_["buffers"];
		if (buffers.size() == 0)
			return true;	// checked when a view needs it
		const json::Value& buffer = buffers[size_t(0)];
		if (buffer.has("uri"))
			return bad("buffer 0 is a separate file; only a .glb's own data is read");
		const std::optional<uint32_t> length = buffer["byteLength"].index();
		if (!length || *length > bin_.size())
			return bad("buffer 0 is longer than the file's binary chunk");
		bufferLength_ = *length;
		return true;
	}

	bool accessor(const json::Value& ref, Accessor& out, std::string_view what, size_t maxCount)
	{
		const std::string name = std::string(what) + "'s accessor";
		const std::optional<uint32_t> index = ref.index();
		if (!index || *index >= doc_["accessors"].size())
			return bad(name + " is missing");
		const json::Value& a = doc_["accessors"][*index];
		if (a.has("sparse"))
			return bad(name + " is sparse, which is not read");
		const std::optional<uint32_t> viewIndex = a["bufferView"].index();
		if (!viewIndex || *viewIndex >= doc_["bufferViews"].size())
			return bad(name + " has no buffer view");
		const json::Value& view = doc_["bufferViews"][*viewIndex];
		if (view["buffer"].index() != std::optional<uint32_t>(0))
			return bad(name + " is not in buffer 0");

		const std::optional<uint32_t> type = a["componentType"].index();
		out.componentType = type.value_or(0);
		const size_t size = componentSize(out.componentType);
		out.components = componentCount(a["type"].string());
		const std::optional<uint32_t> count = a["count"].index();
		if (!size || !out.components || !count || *count == 0)
			return bad(name + " has a bad type or count");
		if (*count > maxCount)
			return bad(name + " has more than " + std::to_string(maxCount) + " elements");
		out.count = *count;
		out.normalized = a["normalized"].isBool() && a["normalized"].boolean();

		// all in 64 bits: every value is below 2^32, so nothing wraps
		const uint64_t element = uint64_t(size) * out.components;
		const uint64_t viewOffset = view["byteOffset"].index().value_or(0);
		const std::optional<uint32_t> viewLength = view["byteLength"].index();
		const uint64_t offset = a["byteOffset"].index().value_or(0);
		uint64_t stride = element;
		if (view.has("byteStride")) {
			const std::optional<uint32_t> s = view["byteStride"].index(252);
			if (!s || *s < element || *s % 4 != 0)
				return bad(name + " has a bad stride");
			stride = *s;
		}
		if (!viewLength || viewOffset + *viewLength > bufferLength_ || (view.has("byteOffset") && !view["byteOffset"].index())
			|| (a.has("byteOffset") && !a["byteOffset"].index()))
			return bad(name + "'s view is outside the binary chunk");
		if (offset + stride * (out.count - 1) + element > *viewLength)
			return bad(name + " runs past its view");
		out.base = bin_.data() + viewOffset + offset;
		out.stride = size_t(stride);
		return true;
	}

	// TEXCOORD_0 and COLOR_0 may be floats or normalized unsigned integers
	static bool floatOrUnorm(const Accessor& a)
	{
		return a.componentType == 5126 || (a.normalized && (a.componentType == 5121 || a.componentType == 5123));
	}

	glm::vec3 toGame(glm::vec3 v) const
	{
		return axis_ == UpAxis::legacy ? glm::vec3(-v.x, -v.y, v.z) : glm::vec3(-v.x, v.y, -v.z);
	}

	uint32_t textureSlot(const json::Value& materialRef)
	{
		std::string name;
		if (const std::optional<uint32_t> m = materialRef.index(); m && *m < doc_["materials"].size()) {
			const json::Value& material = doc_["materials"][*m];
			const std::string& mode = material["alphaMode"].string();
			const bool alpha = mode == "MASK" || mode == "BLEND";
			const std::optional<uint32_t> t = material["pbrMetallicRoughness"]["baseColorTexture"]["index"].index();
			const std::optional<uint32_t> source = t ? doc_["textures"][*t]["source"].index() : std::nullopt;
			if (source) {
				const json::Value& image = doc_["images"][*source];
				const std::string& uri = image["uri"].string();
				name = textureNameFor(!uri.empty() && uri.compare(0, 5, "data:") != 0 ? uri : image["name"].string(), alpha);
			}
		}
		for (uint32_t i = 0; i < mesh_.textures.size(); ++i)
			if (mesh_.textures[i] == name)
				return i;
		mesh_.textures.push_back(name);
		return uint32_t(mesh_.textures.size() - 1);
	}

	static bool finite(glm::vec3 v)
	{
		return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
	}

	bool readNumbers(const json::Value& array, size_t count, float* out, std::string_view what)
	{
		if (!array.isArray() || array.size() != count)
			return bad(std::string("a node's ").append(what) + " is not " + std::to_string(count) + " numbers");
		for (size_t i = 0; i < count; ++i) {
			// a double past float's range has no float: converting it is undefined
			const json::Value& v = array[i];
			if (!v.isNumber() || !(std::fabs(v.number()) <= FLT_MAX))
				return bad(std::string("a node's ").append(what) + " is not " + std::to_string(count) + " numbers");
			out[i] = float(v.number());
		}
		return true;
	}

	bool node(uint32_t index, const glm::mat4& parent, int depth)
	{
		if (index >= used_.size())
			return bad("no node " + std::to_string(index));
		if (used_[index])
			return bad("node " + std::to_string(index) + " is reached twice");
		if (depth > kMaxNodeDepth)
			return bad("nodes nested too deep");
		used_[index] = true;
		const json::Value& n = doc_["nodes"][index];

		glm::mat4 local(1.0f);
		if (n.has("matrix")) {
			float m[16];
			if (!readNumbers(n["matrix"], 16, m, "matrix"))
				return false;
			local = glm::make_mat4(m);	// column-major, as glTF stores it
		} else {
			float t[3] = { 0.0f, 0.0f, 0.0f }, r[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, s[3] = { 1.0f, 1.0f, 1.0f };
			if ((n.has("translation") && !readNumbers(n["translation"], 3, t, "translation"))
				|| (n.has("rotation") && !readNumbers(n["rotation"], 4, r, "rotation"))
				|| (n.has("scale") && !readNumbers(n["scale"], 3, s, "scale")))
				return false;
			// T * R * S, in glTF's column-vector convention (this file makes
			// positions, never an engine matrix). The rotation is the unit
			// quaternion's, x, y, z, w as glTF stores it, written out: the
			// engine's glm helpers follow the engine's row convention.
			float x = r[0], y = r[1], z = r[2], w = r[3];
			const float len = std::sqrt(x * x + y * y + z * z + w * w);
			if (len > 0.0f && std::isfinite(len)) {
				x /= len;
				y /= len;
				z /= len;
				w /= len;
			} else {
				x = y = z = 0.0f;
				w = 1.0f;
			}
			local = glm::mat4(1.0f);
			local[0] = glm::vec4(1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + w * z), 2.0f * (x * z - w * y), 0.0f);
			local[1] = glm::vec4(2.0f * (x * y - w * z), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z + w * x), 0.0f);
			local[2] = glm::vec4(2.0f * (x * z + w * y), 2.0f * (y * z - w * x), 1.0f - 2.0f * (x * x + y * y), 0.0f);
			for (int c = 0; c < 3; ++c)
				local[c] *= s[c];
			local[3] = glm::vec4(t[0], t[1], t[2], 1.0f);
		}
		const glm::mat4 world = parent * local;

		if (n.has("mesh")) {
			const std::optional<uint32_t> m = n["mesh"].index();
			if (!m || *m >= doc_["meshes"].size())
				return bad("node " + std::to_string(index) + " names no mesh");
			for (const json::Value& p : doc_["meshes"][*m]["primitives"].items())
				if (!primitive(p, world))
					return false;
		}
		for (const json::Value& c : n["children"].items()) {
			const std::optional<uint32_t> child = c.index();
			if (!child)
				return bad("a child is not an index");
			if (!node(*child, world, depth + 1))
				return false;
		}
		return true;
	}

	bool primitive(const json::Value& p, const glm::mat4& world)
	{
		if (p.has("mode") && p["mode"].index() != std::optional<uint32_t>(4))
			return bad("a primitive is not triangles");
		const json::Value& attributes = p["attributes"];

		Accessor position;
		if (!accessor(attributes["POSITION"], position, "POSITION", kMaxVertices))
			return false;
		if (vertexCount_ + position.count > kMaxVertices)
			return bad("more than " + std::to_string(kMaxVertices) + " vertices");
		if (position.componentType != 5126 || position.components != 3)
			return bad("POSITION is not three floats");
		const size_t count = position.count;

		Accessor normal, uv, color;
		const bool hasNormal = attributes.has("NORMAL");
		if (hasNormal && (!accessor(attributes["NORMAL"], normal, "NORMAL", count) || normal.count != count
			|| normal.componentType != 5126 || normal.components != 3))
			return bad("NORMAL is not three floats a vertex");
		const bool hasUv = attributes.has("TEXCOORD_0");
		if (hasUv && (!accessor(attributes["TEXCOORD_0"], uv, "TEXCOORD_0", count) || uv.count != count
			|| uv.components != 2 || !floatOrUnorm(uv)))
			return bad("TEXCOORD_0 is not two floats or normalized integers a vertex");
		const bool hasColor = attributes.has("COLOR_0");
		if (hasColor && (!accessor(attributes["COLOR_0"], color, "COLOR_0", count) || color.count != count
			|| (color.components != 3 && color.components != 4) || !floatOrUnorm(color)))
			return bad("COLOR_0 is not three or four floats or normalized integers a vertex");

		Primitive out;
		if (p.has("indices")) {
			Accessor indices;
			if (!accessor(p["indices"], indices, "indices", kMaxTriangles * 3))
				return false;
			if (indices.components != 1 || indices.normalized
				|| (indices.componentType != 5121 && indices.componentType != 5123 && indices.componentType != 5125))
				return bad("indices are not unsigned integers");
			out.indices.resize(indices.count);
			for (size_t i = 0; i < indices.count; ++i) {
				out.indices[i] = indices.getIndex(i);
				if (out.indices[i] >= count)
					return bad("an index is past the vertices");
			}
		} else {
			out.indices.resize(count);
			for (size_t i = 0; i < count; ++i)
				out.indices[i] = uint32_t(i);
		}
		if (out.indices.size() % 3 != 0)
			return bad("an index count is not a multiple of three");
		const size_t triangles = out.indices.size() / 3;
		if (mesh_.triangles + triangles > kMaxTriangles)
			return bad("more than " + std::to_string(kMaxTriangles) + " triangles");

		// normals take the inverse transpose; its direction is the cofactor
		// matrix's, turned when the determinant is negative (the length is
		// put right below). No division: glm_config.h forbids vec3 / float.
		const glm::mat3 linear(world);
		const float det = glm::determinant(linear);
		glm::mat3 normalMatrix(glm::cross(linear[1], linear[2]), glm::cross(linear[2], linear[0]), glm::cross(linear[0], linear[1]));
		if (det < 0.0f)
			normalMatrix = -normalMatrix;

		out.vertices.resize(count);
		std::vector<glm::vec3> points(count), normals(count, glm::vec3(0.0f));
		for (size_t i = 0; i < count; ++i) {
			points[i] = glm::vec3(world * glm::vec4(position.get(i, 0), position.get(i, 1), position.get(i, 2), 1.0f));
			if (!finite(points[i]))
				return bad("a position is not a finite number");
			if (hasNormal)
				normals[i] = normalMatrix * glm::vec3(normal.get(i, 0), normal.get(i, 1), normal.get(i, 2));
		}
		// a mirroring node turns the faces inside out: wind them back
		if (det < 0.0f)
			for (size_t t = 0; t < triangles; ++t)
				std::swap(out.indices[3 * t + 1], out.indices[3 * t + 2]);
		if (!hasNormal) {
			for (size_t t = 0; t < triangles; ++t) {
				const uint32_t* tri = &out.indices[3 * t];
				const glm::vec3 face = glm::cross(points[tri[1]] - points[tri[0]], points[tri[2]] - points[tri[0]]);
				if (finite(face))
					for (int k = 0; k < 3; ++k)
						normals[tri[k]] += face;
			}
		}
		for (size_t i = 0; i < count; ++i) {
			Vertex& v = out.vertices[i];
			const glm::vec3 pos = toGame(points[i]);
			v.position = { pos.x, pos.y, pos.z };
			const float len = glm::length(normals[i]);
			const glm::vec3 nrm = len > 0.0f && std::isfinite(len) ? toGame(normals[i] * (1.0f / len)) : glm::vec3(0.0f, 1.0f, 0.0f);
			v.normal = { nrm.x, nrm.y, nrm.z };
			if (hasUv) {
				const float u = uv.get(i, 0), t = uv.get(i, 1);
				v.uv = { std::isfinite(u) ? u : 0.0f, std::isfinite(t) ? 1.0f - t : 0.0f };
			}
			if (hasColor) {
				uint32_t rgb = 0;
				for (size_t c = 0; c < 3; ++c) {
					const float f = color.get(i, c);
					const float clamped = std::isfinite(f) ? std::min(std::max(f, 0.0f), 1.0f) : 0.0f;
					rgb = rgb << 8 | uint32_t(std::lround(clamped * 255.0f));
				}
				v.argb = 0xff000000u | rgb;
			}
		}

		out.texture = textureSlot(p["material"]);
		vertexCount_ += count;
		mesh_.triangles += triangles;
		mesh_.primitives.push_back(std::move(out));
		return true;
	}

	const json::Value& doc_;
	std::span<const uint8_t> bin_;
	UpAxis axis_;
	std::string& error_;
	uint64_t bufferLength_ = 0;
	std::vector<bool> used_;
	size_t vertexCount_ = 0;
	Mesh mesh_;
};

}

std::string textureNameFor(std::string_view image, bool alpha)
{
	const size_t slash = image.find_last_of("/\\");
	if (slash != std::string_view::npos)
		image.remove_prefix(slash + 1);
	const size_t dot = image.rfind('.');
	if (dot != std::string_view::npos && dot > 0)
		image = image.substr(0, dot);
	if (image.empty())
		return std::string();
	// the game reads names in lower case; anything else a file name might
	// not survive on every system becomes '_'
	std::string stem;
	for (char c : image.substr(0, 200)) {
		if (c >= 'A' && c <= 'Z')
			c = char(c - 'A' + 'a');
		stem += (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ? c : '_';
	}
	if (alpha && stem.compare(0, 2, "a_") != 0)
		stem = "a_" + stem;
	return stem + ".tga";
}

std::optional<Mesh> readGlb(std::span<const uint8_t> bytes, UpAxis axis, std::string& error)
{
	error.clear();
	if (bytes.size() < 20 || le32(bytes.data()) != kMagic)
		return error = "not a .glb file", std::nullopt;
	if (le32(bytes.data() + 4) != 2)
		return error = "not a version 2 .glb", std::nullopt;
	const uint32_t total = le32(bytes.data() + 8);
	if (total > bytes.size() || total < 20)
		return error = "its length is not the file's", std::nullopt;
	bytes = bytes.first(total);

	// chunk 0 is the JSON; a BIN chunk may follow; others are skipped
	const uint32_t jsonLength = le32(bytes.data() + 12);
	if (le32(bytes.data() + 16) != kChunkJson || jsonLength > total - 20)
		return error = "no JSON chunk", std::nullopt;
	const std::string_view text(reinterpret_cast<const char*>(bytes.data() + 20), jsonLength);
	std::span<const uint8_t> bin;
	for (uint64_t at = 20 + (uint64_t(jsonLength) + 3) / 4 * 4; at + 8 <= total;) {
		const uint32_t length = le32(bytes.data() + at);
		const uint32_t type = le32(bytes.data() + at + 4);
		if (length > total - at - 8)
			return error = "a chunk runs past the file", std::nullopt;
		if (type == kChunkBin) {
			bin = bytes.subspan(size_t(at + 8), length);
			break;
		}
		at += 8 + (uint64_t(length) + 3) / 4 * 4;
	}

	std::string jsonError;
	const std::optional<json::Value> doc = json::parse(text, jsonError, 1u << 20);
	if (!doc || !doc->isObject())
		return error = "its JSON: " + (doc ? std::string("not an object") : jsonError), std::nullopt;
	return Reader(*doc, bin, axis, error).read();
}

}
